#include <functional>
#include <memory>
#include <napi.h>

#include "async_callback.h"
#include "functional_callback.h"

using std::unique_ptr;

unique_ptr<AsyncCallback> fn_callback(Napi::Env env, const char *async_name, FnCallback &fn)
{
  Napi::HandleScope scope(env);

  FnCallback *fn_ptr = &fn;
  Napi::Function wrapper = Napi::Function::New(env, [fn_ptr](const Napi::CallbackInfo &info) { (*fn_ptr)(info); });
  return unique_ptr<AsyncCallback>(new AsyncCallback(env, async_name, wrapper));
}

unique_ptr<AsyncCallback> noop_callback(Napi::Env env)
{
  Napi::HandleScope scope(env);

  Napi::Function wrapper = Napi::Function::New(env, [](const Napi::CallbackInfo & /*info*/) {});
  return unique_ptr<AsyncCallback>(new AsyncCallback(env, "@atomium/watcher:noop", wrapper));
}
