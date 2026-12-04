#include <napi.h>
#include <vector>

#include "async_callback.h"

AsyncCallback::AsyncCallback(Napi::Env env, const char *name, const Napi::Function &fn) :
  env{env}, fn{Napi::Persistent(fn)}, context{env, name}
{
  //
}

void AsyncCallback::Call(const std::vector<napi_value> &args)
{
  Napi::HandleScope scope(env);
  Napi::Object target = Napi::Object::New(env);

  fn.Value().MakeCallback(target, args, context);
}

void AsyncCallback::SyncCall(const std::vector<napi_value> &args)
{
  Napi::HandleScope scope(env);
  Napi::Object target = Napi::Object::New(env);

  fn.Value().Call(target, args);
}
