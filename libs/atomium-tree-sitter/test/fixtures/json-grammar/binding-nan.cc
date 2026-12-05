#include <node.h>
#include "nan.h"

using namespace v8;

extern "C" void *tree_sitter_json();

namespace {

NAN_METHOD(New) {}

// Identical to the binding.cc of the nan based tree-sitter grammars.
void Init(Local<Object> exports, Local<Object> module) {
  Local<FunctionTemplate> tpl = Nan::New<FunctionTemplate>(New);
  tpl->SetClassName(Nan::New("Language").ToLocalChecked());
  tpl->InstanceTemplate()->SetInternalFieldCount(1);

  Local<Function> constructor = Nan::GetFunction(tpl).ToLocalChecked();
  Local<Object> instance = constructor->NewInstance(Nan::GetCurrentContext()).ToLocalChecked();
  Nan::SetInternalFieldPointer(instance, 0, tree_sitter_json());

  Nan::Set(instance, Nan::New("name").ToLocalChecked(), Nan::New("json").ToLocalChecked());
  Nan::Set(module, Nan::New("exports").ToLocalChecked(), instance);
}

}  // namespace

static void json_nan_init(v8::Local<v8::Object> exports, v8::Local<v8::Value> module, v8::Local<v8::Context>, void *) {
  Init(exports, module.As<v8::Object>());
}
NODE_MODULE_CONTEXT_AWARE(json_nan, json_nan_init)
