#ifndef MAIN_NOTIFIER_H
#define MAIN_NOTIFIER_H

#include <atomic>
#include <functional>
#include <mutex>
#include <napi.h>

#include "result.h"

// Wakes the JavaScript thread from any other thread. Replaces the former `uv_async_t`: a `Napi::ThreadSafeFunction`
// invokes the handler on the JS thread. Like `uv_async_send`, notifications are coalesced.
//
// The underlying handle is only ref'd while the owner has outstanding work (see `set_keep_alive()`), so an idle
// watcher does not keep the process alive.
class MainNotifier
{
public:
  MainNotifier(Napi::Env env, std::function<void()> handler);

  MainNotifier(const MainNotifier &) = delete;
  MainNotifier(MainNotifier &&) = delete;
  MainNotifier &operator=(const MainNotifier &) = delete;
  MainNotifier &operator=(MainNotifier &&) = delete;

  // Callable from any thread.
  Result<> notify();

  // JS thread only. Ref or unref the event loop handle.
  void set_keep_alive(bool keep);

  // JS thread only. Called when the environment is torn down: after this, `notify()` fails and nothing touches the
  // (node-owned) ThreadSafeFunction any more.
  void detach();

  bool is_attached();

private:
  Napi::Env env;
  Napi::ThreadSafeFunction tsfn;
  std::function<void()> handler;

  std::mutex mutex;
  bool attached{true};
  bool referenced{true};
  std::atomic<bool> pending{false};
};

#endif
