#include <cstdint>
#include <memory>
#include <napi.h>
#include <string>
#include <utility>

#include "hub.h"
#include "napi/all_callback.h"
#include "napi/async_callback.h"
#include "napi/options.h"

using std::endl;
using std::move;
using std::shared_ptr;
using std::string;
using std::unique_ptr;

namespace
{
Napi::Function require_function(const Napi::CallbackInfo &info, size_t index, const char *message)
{
  if (info.Length() <= index || !info[index].IsFunction()) {
    throw Napi::Error::New(info.Env(), message);
  }
  return info[index].As<Napi::Function>();
}

Napi::Object require_object(const Napi::CallbackInfo &info, size_t index, const char *message)
{
  if (info.Length() <= index || info[index].IsUndefined() || info[index].IsNull()) {
    throw Napi::Error::New(info.Env(), message);
  }
  return info[index].ToObject();
}
}  // namespace

Napi::Value configure(const Napi::CallbackInfo &info)
{
  Napi::Env env = info.Env();

  string main_log_file;
  bool main_log_disable = false;
  bool main_log_stderr = false;
  bool main_log_stdout = false;

  string worker_log_file;
  bool worker_log_disable = false;
  bool worker_log_stderr = false;
  bool worker_log_stdout = false;
  uint_fast32_t worker_cache_size = 0;

  string polling_log_file;
  bool polling_log_disable = false;
  bool polling_log_stderr = false;
  bool polling_log_stdout = false;
  uint_fast32_t polling_interval = 0;
  uint_fast32_t polling_throttle = 0;

  Napi::Object options = require_object(info, 0, "configure() requires an option object");
  get_string_option(options, "mainLogFile", main_log_file);
  get_bool_option(options, "mainLogDisable", main_log_disable);
  get_bool_option(options, "mainLogStderr", main_log_stderr);
  get_bool_option(options, "mainLogStdout", main_log_stdout);

  get_string_option(options, "workerLogFile", worker_log_file);
  get_bool_option(options, "workerLogDisable", worker_log_disable);
  get_bool_option(options, "workerLogStderr", worker_log_stderr);
  get_bool_option(options, "workerLogStdout", worker_log_stdout);
  get_uint_option(options, "workerCacheSize", worker_cache_size);

  get_string_option(options, "pollingLogFile", polling_log_file);
  get_bool_option(options, "pollingLogDisable", polling_log_disable);
  get_bool_option(options, "pollingLogStderr", polling_log_stderr);
  get_bool_option(options, "pollingLogStdout", polling_log_stdout);
  get_uint_option(options, "pollingInterval", polling_interval);
  get_uint_option(options, "pollingThrottle", polling_throttle);

  Hub *hub = Hub::get(env);

  unique_ptr<AsyncCallback> callback(new AsyncCallback(env, "@atomium/watcher:configure", require_function(info, 1, "configure() requires a callback function")));
  shared_ptr<AllCallback> all = AllCallback::create(env, move(callback));

  Result<> r = ok_result();

  if (main_log_disable) {
    r &= hub->disable_main_log();
  } else if (!main_log_file.empty()) {
    r &= hub->use_main_log_file(move(main_log_file));
  } else if (main_log_stderr) {
    r &= hub->use_main_log_stderr();
  } else if (main_log_stdout) {
    r &= hub->use_main_log_stdout();
  }

  if (worker_log_disable) {
    r &= hub->disable_worker_log(all->create_callback("@atomium/watcher:binding.configure.disable_worker_log"));
  } else if (!worker_log_file.empty()) {
    r &= hub->use_worker_log_file(
      move(worker_log_file), all->create_callback("@atomium/watcher:binding.configure.use_worker_log_file"));
  } else if (worker_log_stderr) {
    r &=
      hub->use_worker_log_stderr(all->create_callback("@atomium/watcher:binding.configure.use_worker_log_stderr"));
  } else if (worker_log_stdout) {
    r &=
      hub->use_worker_log_stdout(all->create_callback("@atomium/watcher:binding.configure.use_worker_log_stdout"));
  }

  if (worker_cache_size > 0) {
    r &= hub->worker_cache_size(
      worker_cache_size, all->create_callback("@atomium/watcher:binding.configure.worker_cache_size"));
  }

  if (polling_log_disable) {
    r &= hub->disable_polling_log(all->create_callback("@atomium/watcher:binding.configure.disable_polling_log"));
  } else if (!polling_log_file.empty()) {
    r &= hub->use_polling_log_file(
      move(polling_log_file), all->create_callback("@atomium/watcher:binding.configure.use_polling_log_file"));
  } else if (polling_log_stderr) {
    r &= hub->use_polling_log_stderr(
      all->create_callback("@atomium/watcher:binding.configure.use_polling_log_stderr"));
  } else if (polling_log_stdout) {
    r &= hub->use_polling_log_stdout(
      all->create_callback("@atomium/watcher:binding.configure.use_polling_log_stdout"));
  }

  if (polling_interval > 0) {
    r &= hub->set_polling_interval(
      polling_interval, all->create_callback("@atomium/watcher:binding.configure.set_polling_interval"));
  }

  if (polling_throttle > 0) {
    r &= hub->set_polling_throttle(
      polling_throttle, all->create_callback("@atomium/watcher:binding.configure.set_polling_throttle"));
  }

  all->set_result(move(r));
  all->fire_if_empty(true);
  return env.Undefined();
}

Napi::Value watch(const Napi::CallbackInfo &info)
{
  Napi::Env env = info.Env();

  if (info.Length() != 4) {
    throw Napi::Error::New(env, "watch() requires four arguments");
  }

  if (info[0].IsSymbol()) {
    throw Napi::Error::New(env, "watch() requires a string as argument one");
  }
  string root_str = info[0].ToString().Utf8Value();

  Napi::Object options = require_object(info, 1, "watch() requires an option object");

  bool poll = false;
  bool recursive = true;
  get_bool_option(options, "poll", poll);
  get_bool_option(options, "recursive", recursive);

  unique_ptr<AsyncCallback> ack_callback(new AsyncCallback(
    env, "@atomium/watcher:binding.watch.ack", require_function(info, 2, "watch() requires a function as argument three")));
  unique_ptr<AsyncCallback> event_callback(new AsyncCallback(
    env, "@atomium/watcher:binding.watch.event", require_function(info, 3, "watch() requires a function as argument four")));

  Result<> r = Hub::get(env)->watch(move(root_str), poll, recursive, move(ack_callback), move(event_callback));
  if (r.is_error()) {
    throw Napi::Error::New(env, r.get_error());
  }
  return env.Undefined();
}

Napi::Value unwatch(const Napi::CallbackInfo &info)
{
  Napi::Env env = info.Env();

  if (info.Length() != 2) {
    throw Napi::Error::New(env, "unwatch() requires two arguments");
  }

  if (!info[0].IsNumber()) {
    throw Napi::Error::New(env, "unwatch() requires a channel ID as its first argument");
  }
  auto channel_id = static_cast<ChannelID>(info[0].As<Napi::Number>().Uint32Value());

  unique_ptr<AsyncCallback> ack_callback(new AsyncCallback(
    env, "@atomium/watcher:binding.unwatch", require_function(info, 1, "unwatch() requires a function as argument two")));

  Result<> r = Hub::get(env)->unwatch(channel_id, move(ack_callback));
  if (r.is_error()) {
    throw Napi::Error::New(env, r.get_error());
  }
  return env.Undefined();
}

Napi::Value status(const Napi::CallbackInfo &info)
{
  Napi::Env env = info.Env();

  unique_ptr<AsyncCallback> callback(new AsyncCallback(
    env, "@atomium/watcher:binding.status", require_function(info, 0, "status() requires a callback function")));
  Hub::get(env)->status(move(callback));
  return env.Undefined();
}

Napi::Object initialize(Napi::Env env, Napi::Object exports)
{
  Logger::from_env("WATCHER_LOG_MAIN");

  LOGGER << "Initializing module" << endl;
  exports.Set("configure", Napi::Function::New(env, configure, "configure"));
  exports.Set("watch", Napi::Function::New(env, watch, "watch"));
  exports.Set("unwatch", Napi::Function::New(env, unwatch, "unwatch"));
  exports.Set("status", Napi::Function::New(env, status, "status"));
  return exports;
}

NODE_API_MODULE(watcher, initialize)  // NOLINT
