#include <functional>
#include <memory>
#include <nan.h>
#include <v8.h>

#include "async_callback.h"
#include "functional_callback.h"

using Nan::FunctionCallback;
using Nan::FunctionCallbackInfo;
using std::unique_ptr;
using v8::Function;
using v8::Local;
using v8::Value;
void _noop_callback_helper(const FunctionCallbackInfo<Value> & /*info*/)
{
  // Do nothing
}

// Atomium: the original smuggled the FnCallback pointer through an ArrayBuffer backing store
// (v8::ArrayBuffer::Contents / GetContents / New(isolate, data, len) no longer exist in current V8).
// v8::External carries a raw pointer directly and needs no heap payload.
void _fn_callback_helper(const FunctionCallbackInfo<Value> &info)
{
  // Recent V8 requires a type tag on External::Value (Nan::New<External> uses the default tag).
  auto *fn = static_cast<FnCallback *>(info.Data().As<v8::External>()->Value(v8::kExternalPointerTypeTagDefault));
  (*fn)(info);
}

unique_ptr<AsyncCallback> fn_callback(const char *async_name, FnCallback &fn)
{
  Nan::HandleScope scope;

  Local<v8::External> fn_addr = Nan::New<v8::External>(static_cast<void *>(&fn));
  Local<Function> wrapper = Nan::New<Function>(_fn_callback_helper, fn_addr);
  return unique_ptr<AsyncCallback>(new AsyncCallback(async_name, wrapper));
}

unique_ptr<AsyncCallback> noop_callback()
{
  Nan::HandleScope scope;

  Local<Function> wrapper = Nan::New<Function>(_noop_callback_helper);
  return unique_ptr<AsyncCallback>(new AsyncCallback("@atom/watcher:noop", wrapper));
}
