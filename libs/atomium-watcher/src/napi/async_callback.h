#ifndef ASYNC_CALLBACK_H
#define ASYNC_CALLBACK_H

#include <napi.h>
#include <vector>

// Wrap a JavaScript function with an async context so that it fires async_hooks correctly. Must only be created,
// called, and destroyed on the JavaScript thread.
class AsyncCallback
{
public:
  AsyncCallback(Napi::Env env, const char *name, const Napi::Function &fn);
  ~AsyncCallback() = default;

  Napi::Env get_env() const { return env; }

  // Invoke the function in its async scope (like node's MakeCallback). Throws Napi::Error if the callback throws.
  void Call(const std::vector<napi_value> &args);

  // Invoke the function directly, within the caller's current scope.
  void SyncCall(const std::vector<napi_value> &args);

  AsyncCallback(const AsyncCallback &) = delete;
  AsyncCallback(AsyncCallback &&) = delete;
  AsyncCallback &operator=(const AsyncCallback &) = delete;
  AsyncCallback &operator=(AsyncCallback &&original) = delete;

private:
  Napi::Env env;
  Napi::FunctionReference fn;
  Napi::AsyncContext context;
};

#endif
