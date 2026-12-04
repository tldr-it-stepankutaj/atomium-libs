#include "../includes/NSFW.h"

#include <chrono>
#include <cmath>
#include <utility>

namespace {

bool isUint32(const Napi::Value &value) {
  if (!value.IsNumber()) {
    return false;
  }
  double d = value.As<Napi::Number>().DoubleValue();
  return std::isfinite(d) && d >= 0 && d <= 4294967295.0 && std::floor(d) == d && !(d == 0 && std::signbit(d));
}

[[noreturn]] void throwError(Napi::Env env, const char *message) {
  throw Napi::Error::New(env, message);
}

}  // namespace

// ---- Start / Stop workers -------------------------------------------------

class NSFW::StartWorker : public Napi::AsyncWorker {
public:
  StartWorker(Napi::Function callback, NSFW *nsfw) : Napi::AsyncWorker(callback, "nsfw.start"), mNSFW(nsfw) {}

  void Execute() override {
    try {
      std::lock_guard<std::mutex> lock(mNSFW->mStateMutex);
      NativeInterface *iface = new NativeInterface(mNSFW->mPath);
      if (iface->isWatching()) {
        mNSFW->mInterface = iface;
        mNSFW->mRunning = true;
        mNSFW->mPollThread = std::thread(&NSFW::pollForEvents, mNSFW);
      } else {
        delete iface;
      }
      mNSFW->mStarting = false;
    } catch (const std::exception &e) {
      {
        std::lock_guard<std::mutex> lock(mNSFW->mStateMutex);
        mNSFW->mStarting = false;
      }
      SetError(e.what());
    }
  }

  void OnOK() override {
    Napi::Env env = Env();
    Napi::HandleScope scope(env);
    bool watching;
    {
      std::lock_guard<std::mutex> lock(mNSFW->mStateMutex);
      watching = mNSFW->mInterface != nullptr;
    }
    if (!watching) {
      mNSFW->releaseJsResources();
      Callback().Call(env.Global(), {Napi::Error::New(env, "NSFW was unable to start watching that directory.").Value()});
    } else {
      Callback().Call(env.Global(), {});
    }
  }

  void OnError(const Napi::Error &e) override {
    mNSFW->releaseJsResources();
    Callback().Call(Env().Global(), {e.Value()});
  }

private:
  NSFW *mNSFW;
};

class NSFW::StopWorker : public Napi::AsyncWorker {
public:
  StopWorker(Napi::Function callback, NSFW *nsfw) : Napi::AsyncWorker(callback, "nsfw.stop"), mNSFW(nsfw) {}

  void Execute() override {
    mNSFW->shutdownThread();
    std::lock_guard<std::mutex> lock(mNSFW->mStateMutex);
    delete mNSFW->mInterface;
    mNSFW->mInterface = nullptr;
    mNSFW->mStopping = false;
  }

  void OnOK() override {
    Napi::Env env = Env();
    Napi::HandleScope scope(env);
    mNSFW->releaseJsResources();
    Callback().Call(env.Global(), {});
  }

  void OnError(const Napi::Error &e) override {
    mNSFW->releaseJsResources();
    Callback().Call(Env().Global(), {e.Value()});
  }

private:
  NSFW *mNSFW;
};

// ---- NSFW -----------------------------------------------------------------

Napi::Function NSFW::Init(Napi::Env env) {
  return DefineClass(env, "NSFW", {
    InstanceMethod("start", &NSFW::Start),
    InstanceMethod("stop", &NSFW::Stop),
  });
}

NSFW::NSFW(const Napi::CallbackInfo &info) :
  Napi::ObjectWrap<NSFW>(info),
  mDebounceMS(0),
  mHasTsfn(false),
  mInterface(nullptr),
  mStarting(false),
  mStopping(false),
  mRunning(false) {
  Napi::Env env = info.Env();

  if (info.Length() < 1 || !isUint32(info[0])) {
    throwError(env, "First argument of constructor must be a positive integer.");
  }
  if (info.Length() < 2 || !info[1].IsString()) {
    throwError(env, "Second argument of constructor must be a path.");
  }
  if (info.Length() < 3 || !info[2].IsFunction()) {
    throwError(env, "Third argument of constructor must be a callback.");
  }
  if (info.Length() < 4 || !info[3].IsFunction()) {
    throwError(env, "Fourth argument of constructor must be a callback.");
  }

  mDebounceMS = info[0].As<Napi::Number>().Uint32Value();
  mPath = info[1].As<Napi::String>().Utf8Value();
  mEventCallback = Napi::Persistent(info[2].As<Napi::Function>());
  mErrorCallback = Napi::Persistent(info[3].As<Napi::Function>());
}

NSFW::~NSFW() {
  // Only reached on garbage collection (the wrapper is pinned while running) or environment teardown.
  shutdownThread();
  delete mInterface;
  mInterface = nullptr;
}

void NSFW::shutdownThread() {
  {
    std::lock_guard<std::mutex> lock(mWaitMutex);
    mRunning = false;
  }
  mWaitCv.notify_all();
  if (mPollThread.joinable()) {
    mPollThread.join();
  }
}

void NSFW::releaseJsResources() {
  if (mHasTsfn) {
    mEventTsfn.Release();
    mErrorTsfn.Release();
    mHasTsfn = false;
  }
  if (!mSelfRef.IsEmpty()) {
    mSelfRef.Reset();
  }
}

void NSFW::waitFor(uint32_t ms) {
  std::unique_lock<std::mutex> lock(mWaitMutex);
  mWaitCv.wait_for(lock, std::chrono::milliseconds(ms), [this] { return !mRunning.load(); });
}

void NSFW::pollForEvents() {
  while (mRunning) {
    if (mInterface->hasErrored()) {
      auto *payload = new ErrorPayload{mInterface->getError()};
      napi_status status = mErrorTsfn.NonBlockingCall(payload, [](Napi::Env env, Napi::Function callback, ErrorPayload *data) {
        std::unique_ptr<ErrorPayload> owned(data);
        if (env == nullptr || callback.IsEmpty()) {
          return;
        }
        callback.Call(env.Global(), {Napi::String::New(env, owned->error)});
      });
      if (status != napi_ok) {
        delete payload;
      }
      mRunning = false;
      break;
    }

    auto events = mInterface->getEvents();
    if (events == nullptr) {
      waitFor(50);
      continue;
    }

    auto *payload = new EventPayload{std::move(events)};
    napi_status status = mEventTsfn.NonBlockingCall(payload, [](Napi::Env env, Napi::Function callback, EventPayload *data) {
      std::unique_ptr<EventPayload> owned(data);
      if (env == nullptr || callback.IsEmpty()) {
        return;
      }
      Napi::HandleScope scope(env);
      const auto &events = *owned->events;
      Napi::Array eventArray = Napi::Array::New(env, events.size());
      for (size_t i = 0; i < events.size(); ++i) {
        const Event &event = *events[i];
        Napi::Object jsEvent = Napi::Object::New(env);
        jsEvent.Set("action", Napi::Number::New(env, static_cast<double>(event.type)));
        jsEvent.Set("directory", Napi::String::New(env, event.fromDirectory));
        if (event.type == RENAMED) {
          jsEvent.Set("oldFile", Napi::String::New(env, event.fromFile));
          jsEvent.Set("newDirectory", Napi::String::New(env, event.toDirectory));
          jsEvent.Set("newFile", Napi::String::New(env, event.toFile));
        } else {
          jsEvent.Set("file", Napi::String::New(env, event.fromFile));
        }
        eventArray.Set(static_cast<uint32_t>(i), jsEvent);
      }
      callback.Call(env.Global(), {eventArray});
    });
    if (status != napi_ok) {
      delete payload;
      if (status == napi_closing) {
        // The environment is shutting down; nobody can receive events any more.
        mRunning = false;
        break;
      }
    }

    waitFor(mDebounceMS);
  }
}

Napi::Value NSFW::Start(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();

  if (info.Length() < 1 || !info[0].IsFunction()) {
    throwError(env, "Must provide callback to start.");
  }
  Napi::Function callback = info[0].As<Napi::Function>();

  {
    std::lock_guard<std::mutex> lock(mStateMutex);
    if (mInterface != nullptr || mStarting || mStopping) {
      callback.Call(env.Global(), {Napi::Error::New(env, "This NSFW cannot be started, because it is already running.").Value()});
      return env.Undefined();
    }
    mStarting = true;
  }

  mEventTsfn = Napi::ThreadSafeFunction::New(env, mEventCallback.Value(), "nsfw.events", 0, 1);
  mErrorTsfn = Napi::ThreadSafeFunction::New(env, mErrorCallback.Value(), "nsfw.errors", 0, 1);
  mHasTsfn = true;
  mSelfRef = Napi::Persistent(info.This().As<Napi::Object>());

  (new StartWorker(callback, this))->Queue();
  return env.Undefined();
}

Napi::Value NSFW::Stop(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();

  if (info.Length() < 1 || !info[0].IsFunction()) {
    throwError(env, "Must provide callback to stop.");
  }
  Napi::Function callback = info[0].As<Napi::Function>();

  {
    std::lock_guard<std::mutex> lock(mStateMutex);
    if (mInterface == nullptr || mStopping) {
      callback.Call(env.Global(), {Napi::Error::New(env, "This NSFW cannot be stopped, because it is not running.").Value()});
      return env.Undefined();
    }
    mStopping = true;
  }

  (new StopWorker(callback, this))->Queue();
  return env.Undefined();
}

static Napi::Object InitModule(Napi::Env env, Napi::Object exports) {
  exports.Set("NSFW", NSFW::Init(env));
  return exports;
}

NODE_API_MODULE(nsfw, InitModule)
