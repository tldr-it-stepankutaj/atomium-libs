#ifndef NSFW_H
#define NSFW_H

// N-API binding (node-addon-api). ABI-stable: one binary works for every Node / Electron version.
#include "NativeInterface.h"
#include <napi.h>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class NSFW : public Napi::ObjectWrap<NSFW> {
public:
  static Napi::Function Init(Napi::Env env);

  explicit NSFW(const Napi::CallbackInfo &info);
  ~NSFW();

private:
  struct EventPayload {
    std::unique_ptr<std::vector<std::unique_ptr<Event>>> events;
  };
  struct ErrorPayload {
    std::string error;
  };

  class StartWorker;
  class StopWorker;

  Napi::Value Start(const Napi::CallbackInfo &info);
  Napi::Value Stop(const Napi::CallbackInfo &info);

  void pollForEvents();
  // Waits up to `ms` milliseconds; returns early when stopped.
  void waitFor(uint32_t ms);
  void shutdownThread();
  void releaseJsResources();

  uint32_t mDebounceMS;
  std::string mPath;
  Napi::FunctionReference mEventCallback;
  Napi::FunctionReference mErrorCallback;
  // Keeps the JS wrapper object alive while the watcher is running.
  Napi::ObjectReference mSelfRef;

  // Thread-safe functions used by the poll thread to call back into JS.
  Napi::ThreadSafeFunction mEventTsfn;
  Napi::ThreadSafeFunction mErrorTsfn;
  bool mHasTsfn;

  std::mutex mStateMutex;
  NativeInterface *mInterface;
  bool mStarting;
  bool mStopping;

  std::thread mPollThread;
  std::atomic<bool> mRunning;
  std::mutex mWaitMutex;
  std::condition_variable mWaitCv;
};

#endif
