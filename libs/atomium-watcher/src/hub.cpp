#include <map>
#include <memory>
#include <napi.h>
#include <set>
#include <string>
#include <utility>
#include <uv.h>
#include <vector>

#include "hub.h"
#include "log.h"
#include "main_notifier.h"
#include "message.h"
#include "napi/all_callback.h"
#include "napi/async_callback.h"
#include "napi/functional_callback.h"
#include "polling/polling_thread.h"
#include "result.h"
#include "status.h"
#include "worker/worker_thread.h"

using std::endl;
using std::map;
using std::move;
using std::multimap;
using std::set;
using std::shared_ptr;
using std::string;
using std::unique_ptr;
using std::vector;

Hub *Hub::the_hub = nullptr;

Hub::Hub(Napi::Env env) :
  env{env},
  notifier(env, [this]() { handle_events(); }),
  worker_thread(&notifier),
  polling_thread(&notifier),
  next_command_id{NULL_COMMAND_ID + 1},
  next_channel_id{NULL_CHANNEL_ID + 1},
  next_request_id{NULL_REQUEST_ID + 1}
{
  report_errable(worker_thread);
  report_errable(polling_thread);

  // Stop the worker threads from touching the (node-owned) thread-safe function once the environment goes away.
  MainNotifier *n = &notifier;
  env.AddCleanupHook([n]() { n->detach(); });

  report_if_error(worker_thread.run());
  freeze();
}

Result<> Hub::watch(string &&root,
  bool poll,
  bool recursive,
  unique_ptr<AsyncCallback> ack_callback,
  unique_ptr<AsyncCallback> event_callback)
{
  if (!check_async(ack_callback)) return ok_result();

  ChannelID channel_id = next_channel_id;
  next_channel_id++;

  channel_callbacks.emplace(channel_id, move(event_callback));

  if (poll) {
    return send_command(
      polling_thread, CommandPayloadBuilder::add(channel_id, move(root), recursive, 1), move(ack_callback));
  }

  return send_command(
    worker_thread, CommandPayloadBuilder::add(channel_id, move(root), recursive, 1), move(ack_callback));
}

Result<> Hub::unwatch(ChannelID channel_id, unique_ptr<AsyncCallback> &&ack_callback)
{
  if (!check_async(ack_callback)) return ok_result();

  string root;
  shared_ptr<AllCallback> all = AllCallback::create(env, move(ack_callback));

  Result<> r = ok_result();
  r &= send_command(
    worker_thread, CommandPayloadBuilder::remove(channel_id), all->create_callback("@atomium/watcher:hub.unwatch.worker"));
  r &= send_command(polling_thread,
    CommandPayloadBuilder::remove(channel_id),
    all->create_callback("@atom/worker:hub.unwatch.polling"));

  auto maybe_event_callback = channel_callbacks.find(channel_id);
  if (maybe_event_callback == channel_callbacks.end()) {
    LOGGER << "Channel " << channel_id << " already has no event callback." << endl;
    update_keep_alive();
    return r;
  }
  channel_callbacks.erase(maybe_event_callback);
  update_keep_alive();
  return r;
}

Result<> Hub::status(std::unique_ptr<AsyncCallback> &&status_callback)
{
  if (!check_async(status_callback)) return ok_result();

  RequestID request_id = next_request_id;
  next_request_id++;

  unique_ptr<StatusReq> req{new StatusReq(move(status_callback))};

  // Main thread statistics
  req->status.pending_callback_count = pending_callbacks.size();
  req->status.channel_callback_count = channel_callbacks.size();

  status_reqs.emplace(request_id, move(req));

  Result<> r = ok_result();
  r &= send_command(worker_thread, CommandPayloadBuilder::status(request_id), noop_callback(env), false);
  r &= send_command(polling_thread, CommandPayloadBuilder::status(request_id), noop_callback(env), false);
  return r;
}

void Hub::handle_events()
{
  handle_events_from(worker_thread);
  handle_events_from(polling_thread);

  update_keep_alive();

  if (deferred_error) {
    // A JavaScript callback threw. Let the exception surface now that our own bookkeeping is consistent.
    std::unique_ptr<Napi::Error> err = move(deferred_error);
    throw *err;
  }
}

// Only hold the event loop open while there is something that a worker thread may still report back to JavaScript.
void Hub::update_keep_alive()
{
  bool outstanding = pending_callbacks.size() > unacked_commands.size() || !channel_callbacks.empty() || !status_reqs.empty();
  notifier.set_keep_alive(outstanding);
}

template <class F>
void Hub::guarded(F &&fn)
{
  try {
    fn();
  } catch (const Napi::Error &e) {
    if (!deferred_error) deferred_error.reset(new Napi::Error(e));
  }
}

Result<> Hub::send_command(
  Thread &thread, CommandPayloadBuilder &&builder, std::unique_ptr<AsyncCallback> callback, bool expect_ack)
{
  CommandID command_id = next_command_id;
  builder.set_id(command_id);
  Message command(builder.build());
  pending_callbacks.emplace(command_id, move(callback));
  if (!expect_ack) unacked_commands.insert(command_id);
  next_command_id++;

  LOGGER << "Sending command " << command << " to " << thread << "." << endl;
  Result<bool> sr = thread.send(move(command));
  if (sr.is_error()) return sr.propagate();
  update_keep_alive();
  if (sr.get_value()) handle_events();
  return ok_result();
}

bool Hub::check_async(const std::unique_ptr<AsyncCallback> &callback)
{
  if (is_healthy()) return true;

  Napi::HandleScope scope(env);
  callback->SyncCall({Napi::Error::New(env, get_message()).Value()});
  return false;
}

void Hub::handle_events_from(Thread &thread)
{
  Napi::HandleScope scope(env);
  bool repeat = true;

  unique_ptr<vector<Message>> accepted = thread.receive_all();
  if (!accepted) {
    // No events to process.
    return;
  }

  map<ChannelID, vector<Napi::Object>> to_deliver;
  multimap<ChannelID, Napi::Value> errors;
  set<ChannelID> to_unwatch;

  for (Message &message : *accepted) {
    const AckPayload *ack = message.as_ack();
    if (ack != nullptr) {
      LOGGER << "Received ack message " << message << "." << endl;

      auto maybe_callback = pending_callbacks.find(ack->get_key());
      if (maybe_callback == pending_callbacks.end()) {
        LOGGER << "Ignoring unexpected ack " << message << "." << endl;
        continue;
      }

      unique_ptr<AsyncCallback> callback = move(maybe_callback->second);
      pending_callbacks.erase(maybe_callback);
      unacked_commands.erase(ack->get_key());

      ChannelID channel_id = ack->get_channel_id();
      if (ack->was_successful()) {
        std::vector<napi_value> argv = {env.Null(), Napi::Number::New(env, channel_id)};
        guarded([&]() { callback->Call(argv); });
      } else {
        std::vector<napi_value> argv = {Napi::Error::New(env, ack->get_message()).Value(), env.Null()};
        guarded([&]() { callback->Call(argv); });
      }

      continue;
    }

    const FileSystemPayload *fs = message.as_filesystem();
    if (fs != nullptr) {
      LOGGER << "Received filesystem event message " << message << "." << endl;

      ChannelID channel_id = fs->get_channel_id();

      Napi::Object js_event = Napi::Object::New(env);
      js_event.Set("action", Napi::Number::New(env, static_cast<int>(fs->get_filesystem_action())));
      js_event.Set("kind", Napi::Number::New(env, static_cast<int>(fs->get_entry_kind())));
      js_event.Set("oldPath", Napi::String::New(env, fs->get_old_path()));
      js_event.Set("path", Napi::String::New(env, fs->get_path()));

      to_deliver[channel_id].push_back(js_event);
      continue;
    }

    const CommandPayload *command = message.as_command();
    if (command != nullptr) {
      LOGGER << "Received command message " << message << "." << endl;

      if (command->get_action() == COMMAND_DRAIN) {
        Result<bool> dr = thread.drain();
        if (dr.is_error()) {
          LOGGER << "Unable to drain dead letter office: " << dr << "." << endl;
        } else if (dr.get_value()) {
          repeat = true;
        }
      } else if (command->get_action() == COMMAND_ADD && &thread == &worker_thread) {
        polling_thread.send(move(message));
      } else {
        LOGGER << "Ignoring unexpected command." << endl;
      }

      continue;
    }

    const ErrorPayload *error = message.as_error();
    if (error != nullptr) {
      LOGGER << "Received error message " << message << "." << endl;

      const ChannelID &channel_id = error->get_channel_id();

      Napi::Value js_err = Napi::Error::New(env, error->get_message()).Value();
      errors.emplace(channel_id, js_err);

      if (error->was_fatal()) {
        to_unwatch.insert(channel_id);
      }

      continue;
    }

    const StatusPayload *status = message.as_status();
    if (status != nullptr) {
      LOGGER << "Received status message " << message << "." << endl;

      const RequestID &request_id = status->get_request_id();

      auto req = status_reqs.find(request_id);
      if (req == status_reqs.end()) {
        LOGGER << "Unrecognized request ID " << request_id << "." << endl;
        continue;
      }

      Status &s = req->second->status;
      if (&thread == &worker_thread) {
        s.assimilate_worker_status(status->get_status());
      } else if (&thread == &polling_thread) {
        s.assimilate_polling_status(status->get_status());
      } else {
        LOGGER << "Unknown thread." << endl;
        continue;
      }

      if (s.complete()) {
        handle_completed_status(*(req->second));
        status_reqs.erase(req);
        LOGGER << "Status request " << request_id << " has been completed." << endl;
      }

      continue;
    }

    LOGGER << "Received unexpected message " << message << "." << endl;
  }

  for (auto &pair : to_deliver) {
    const ChannelID &channel_id = pair.first;
    vector<Napi::Object> &js_events = pair.second;

    auto maybe_callback = channel_callbacks.find(channel_id);
    if (maybe_callback == channel_callbacks.end()) {
      LOGGER << "Ignoring unexpected filesystem event channel " << channel_id << "." << endl;
      continue;
    }
    shared_ptr<AsyncCallback> callback = maybe_callback->second;

    LOGGER << "Dispatching " << js_events.size() << " event(s) on channel " << channel_id << " to the node callback."
           << endl;

    Napi::Array js_array = Napi::Array::New(env, js_events.size());

    uint32_t index = 0;
    for (auto &js_event : js_events) {
      js_array.Set(index, js_event);
      index++;
    }

    std::vector<napi_value> argv = {env.Null(), js_array};
    guarded([&]() { callback->Call(argv); });
  }

  for (auto &pair : errors) {
    const ChannelID &channel_id = pair.first;
    Napi::Value &err = pair.second;

    auto maybe_callback = channel_callbacks.find(channel_id);
    if (maybe_callback == channel_callbacks.end()) {
      LOGGER << "Error reported for unexpected channel " << channel_id << "." << endl;
      continue;
    }
    shared_ptr<AsyncCallback> callback = maybe_callback->second;

    LOGGER << "Report an error on channel " << channel_id << " to the node callback." << endl;

    std::vector<napi_value> argv = {err};
    guarded([&]() { callback->Call(argv); });
  }

  for (const ChannelID &channel_id : to_unwatch) {
    Result<> er = unwatch(channel_id, noop_callback(env));
    if (er.is_error()) LOGGER << "Unable to unwatch fatally errored channel " << channel_id << "." << endl;
  }

  if (repeat) handle_events_from(thread);
}

void Hub::handle_completed_status(StatusReq &req)
{
  Status &status = req.status;

  Napi::Object status_object = Napi::Object::New(env);

  // Main thread
  status_object.Set("pendingCallbackCount", Napi::Number::New(env, static_cast<uint32_t>(status.pending_callback_count)));
  status_object.Set("channelCallbackCount", Napi::Number::New(env, static_cast<uint32_t>(status.channel_callback_count)));

  // Worker thread
  status_object.Set("workerThreadState", Napi::String::New(env, status.worker_thread_state));
  status_object.Set("workerThreadOk", Napi::String::New(env, status.worker_thread_ok));
  status_object.Set("workerInSize", Napi::Number::New(env, static_cast<uint32_t>(status.worker_in_size)));
  status_object.Set("workerInOk", Napi::String::New(env, status.worker_in_ok));
  status_object.Set("workerOutSize", Napi::Number::New(env, static_cast<uint32_t>(status.worker_out_size)));
  status_object.Set("workerOutOk", Napi::String::New(env, status.worker_out_ok));

  status_object.Set("workerSubscriptionCount", Napi::Number::New(env, static_cast<uint32_t>(status.worker_subscription_count)));
#ifdef PLATFORM_MACOS
  status_object.Set("workerRenameBufferSize", Napi::Number::New(env, static_cast<uint32_t>(status.worker_rename_buffer_size)));
  status_object.Set("workerRecentFileCacheSize", Napi::Number::New(env, static_cast<uint32_t>(status.worker_recent_file_cache_size)));
#endif
#ifdef PLATFORM_LINUX
  status_object.Set("workerWatchDescriptorCount", Napi::Number::New(env, static_cast<uint32_t>(status.worker_watch_descriptor_count)));
  status_object.Set("workerChannelCount", Napi::Number::New(env, static_cast<uint32_t>(status.worker_channel_count)));
  status_object.Set("workerCookieJarSize", Napi::Number::New(env, static_cast<uint32_t>(status.worker_cookie_jar_size)));
#endif

  // Polling thread
  status_object.Set("pollingThreadState", Napi::String::New(env, status.polling_thread_state));
  status_object.Set("pollingThreadOk", Napi::String::New(env, status.polling_thread_ok));
  status_object.Set("pollingInSize", Napi::Number::New(env, static_cast<uint32_t>(status.polling_in_size)));
  status_object.Set("pollingInOk", Napi::String::New(env, status.polling_in_ok));
  status_object.Set("pollingOutSize", Napi::Number::New(env, static_cast<uint32_t>(status.polling_out_size)));
  status_object.Set("pollingOutOk", Napi::String::New(env, status.polling_out_ok));
  status_object.Set("pollingRootCount", Napi::Number::New(env, static_cast<uint32_t>(status.polling_root_count)));
  status_object.Set("pollingEntryCount", Napi::Number::New(env, static_cast<uint32_t>(status.polling_entry_count)));

  std::vector<napi_value> argv = {env.Null(), status_object};
  guarded([&]() { req.callback->Call(argv); });
}
