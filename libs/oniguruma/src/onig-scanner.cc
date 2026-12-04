#include "onig-scanner.h"

#include <memory>
#include <stdexcept>

#include "onig-scanner-worker.h"

Napi::Function OnigScanner::Init(Napi::Env env) {
  return DefineClass(env, "OnigScanner", {
    InstanceMethod("_findNextMatch", &OnigScanner::FindNextMatch),
    InstanceMethod("_findNextMatchSync", &OnigScanner::FindNextMatchSync),
  });
}

OnigScanner::OnigScanner(const Napi::CallbackInfo& info) : Napi::ObjectWrap<OnigScanner>(info) {
  Napi::Env env = info.Env();
  if (info.Length() < 1 || !info[0].IsArray()) {
    throw Napi::TypeError::New(env, "Argument must be an array of regular expression sources");
  }
  Napi::Array sources = info[0].As<Napi::Array>();
  uint32_t length = sources.Length();
  regExps.resize(length);
  for (uint32_t i = 0; i < length; i++) {
    std::string source = sources.Get(i).ToString().Utf8Value();
    try {
      regExps[i] = shared_ptr<OnigRegExp>(new OnigRegExp(source));
    } catch (const std::runtime_error& e) {
      throw Napi::Error::New(env, e.what());
    }
  }
  searcher = shared_ptr<OnigSearcher>(new OnigSearcher(regExps));
}

Napi::Value OnigScanner::ResultToJs(Napi::Env env, OnigResult* result, const OnigString* source) {
  int resultCount = result->Count();
  Napi::Array captures = Napi::Array::New(env, resultCount);
  for (int index = 0; index < resultCount; index++) {
    int captureStart = source->ConvertUtf8OffsetToUtf16(result->LocationAt(index));
    int captureEnd = source->ConvertUtf8OffsetToUtf16(result->LocationAt(index) + result->LengthAt(index));

    Napi::Object capture = Napi::Object::New(env);
    capture.Set("index", Napi::Number::New(env, index));
    capture.Set("start", Napi::Number::New(env, captureStart));
    capture.Set("end", Napi::Number::New(env, captureEnd));
    capture.Set("length", Napi::Number::New(env, captureEnd - captureStart));
    captures.Set(static_cast<uint32_t>(index), capture);
  }

  Napi::Object match = Napi::Object::New(env);
  match.Set("index", Napi::Number::New(env, result->Index()));
  match.Set("captureIndices", captures);
  return match;
}

Napi::Value OnigScanner::FindNextMatchSync(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 2 || !info[1].IsNumber()) throw Napi::TypeError::New(env, "Start position must be a number");
  int charOffset = info[1].As<Napi::Number>().Int32Value();

  std::unique_ptr<OnigString> temporary;
  OnigString* source;
  if (info[0].IsString()) {
    temporary.reset(new OnigString(info[0].As<Napi::String>()));
    source = temporary.get();
  } else {
    Napi::Function ctor = env.GetInstanceData<OnigAddonData>()->onigStringCtor.Value();
    if (!info[0].IsObject() || !info[0].As<Napi::Object>().InstanceOf(ctor)) {
      throw Napi::TypeError::New(env, "First argument must be a string or an OnigString");
    }
    source = OnigStringWrap::Unwrap(info[0].As<Napi::Object>())->string();
  }

  try {
    shared_ptr<OnigResult> bestResult = searcher->Search(source, charOffset);
    if (bestResult == nullptr) return env.Null();
    return ResultToJs(env, bestResult.get(), source);
  } catch (const std::runtime_error& e) {
    throw Napi::Error::New(env, e.what());
  }
}

Napi::Value OnigScanner::FindNextMatch(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 3 || !info[1].IsNumber() || !info[2].IsFunction()) {
    throw Napi::TypeError::New(env, "Expected (string, startPosition, callback)");
  }
  // An OnigString object is accepted too (its toString() returns the content).
  Napi::String string = info[0].IsString() ? info[0].As<Napi::String>() : info[0].ToString();
  int charOffset = info[1].As<Napi::Number>().Int32Value();

  OnigScannerWorker* worker = new OnigScannerWorker(info[2].As<Napi::Function>(), regExps, string, charOffset);
  worker->Queue();
  return env.Undefined();
}

Napi::Object InitModule(Napi::Env env, Napi::Object exports) {
  OnigAddonData* data = new OnigAddonData();
  env.SetInstanceData(data);
  Napi::Function onigString = OnigStringWrap::Init(env);
  data->onigStringCtor = Napi::Persistent(onigString);
  exports.Set("OnigScanner", OnigScanner::Init(env));
  exports.Set("OnigString", onigString);
  return exports;
}

NODE_API_MODULE(onig_scanner, InitModule)
