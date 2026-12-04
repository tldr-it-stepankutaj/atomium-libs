#include <functional>
#include <mutex>
#include <napi.h>
#include <utility>

#include "main_notifier.h"
#include "result.h"

MainNotifier::MainNotifier(Napi::Env env, std::function<void()> handler) : env{env}, handler{std::move(handler)}
{
  // The JS function is never called: the handler runs from the call-js trampoline on the JS thread. A function must
  // still be supplied. It starts out ref'd; we un-ref it right away, and Hub re-refs it while work is outstanding.
  Napi::Function placeholder = Napi::Function::New(env, [](const Napi::CallbackInfo & /*info*/) {});
  tsfn = Napi::ThreadSafeFunction::New(env, placeholder, "@atomium/watcher:main-notifier", 0, 1);
  tsfn.Unref(env);
  referenced = false;
}

Result<> MainNotifier::notify()
{
  std::lock_guard<std::mutex> lock(mutex);
  if (!attached) {
    return error_result("The JavaScript environment has been torn down");
  }

  if (pending.exchange(true)) {
    // A wake-up is already queued and has not run yet; it will observe everything enqueued so far.
    return ok_result();
  }

  napi_status status = tsfn.NonBlockingCall(this, [](Napi::Env /*env*/, Napi::Function /*cb*/, MainNotifier *self) {
    self->pending.store(false);
    self->handler();
  });
  if (status != napi_ok) {
    pending.store(false);
    return error_result("Unable to notify the JavaScript thread");
  }

  return ok_result();
}

void MainNotifier::set_keep_alive(bool keep)
{
  std::lock_guard<std::mutex> lock(mutex);
  if (!attached || keep == referenced) return;

  if (keep) {
    tsfn.Ref(env);
  } else {
    tsfn.Unref(env);
  }
  referenced = keep;
}

void MainNotifier::detach()
{
  std::lock_guard<std::mutex> lock(mutex);
  attached = false;
}

bool MainNotifier::is_attached()
{
  std::lock_guard<std::mutex> lock(mutex);
  return attached;
}
