#include <vector>
#include <string>
#include <utility>
#include <napi.h>
#include "spellchecker.h"
#include "worker.h"

using namespace spellchecker;

namespace {

// Mirrors Nan::Utf8String: any value is coerced with ToString().
std::string ToUtf8(const Napi::Value& value) {
  return value.ToString().Utf8Value();
}

class Spellchecker : public Napi::ObjectWrap<Spellchecker> {
  SpellcheckerImplementation* impl;

  Napi::Value SetSpellcheckerType(const Napi::CallbackInfo& info) {
    Napi::Env env = info.Env();

    if (info.Length() < 1) {
      throw Napi::Error::New(env, "Bad argument: missing mode");
    }

    // If we already have an implementation, then we want to complain because
    // we can't handle reinitializing the dictionary paths.
    if (impl) {
      throw Napi::Error::New(env, "Cannot call SetSpellcheckerType after the dictionary has been configured or used");
    }

    // Make sure we have a sane value for our enumeration.
    int modeNumber = info[0].ToNumber().Int32Value();
    int spellcheckerType = USE_SYSTEM_DEFAULTS;

    switch (modeNumber)
    {
      case 0:
        break;
      case 1:
        spellcheckerType = ALWAYS_USE_SYSTEM;
        break;
      case 2:
        spellcheckerType = ALWAYS_USE_HUNSPELL;
        break;
      default:
        throw Napi::Error::New(env, "Bad argument: SetSpellcheckerType must be given 0, 1, or 2 as a parameter");
    }

    // Create a new one with the appropriate checker type.
    impl = SpellcheckerFactory::CreateSpellchecker(spellcheckerType);
    return env.Undefined();
  }

  Napi::Value SetDictionary(const Napi::CallbackInfo& info) {
    Napi::Env env = info.Env();

    if (info.Length() < 2) {
      throw Napi::Error::New(env, "Bad arguments");
    }

    std::string language = ToUtf8(info[0]);
    std::string directory = ToUtf8(info[1]);

    // Make sure we have the implementation loaded.
    EnsureLoadedImplementation();

    bool result = impl->SetDictionary(language, directory);
    return Napi::Boolean::New(env, result);
  }

  Napi::Value IsMisspelled(const Napi::CallbackInfo& info) {
    Napi::Env env = info.Env();
    if (info.Length() < 1) {
      throw Napi::Error::New(env, "Bad argument");
    }

    std::string word = ToUtf8(info[0]);

    // Make sure we have the implementation loaded.
    EnsureLoadedImplementation();

    return Napi::Boolean::New(env, impl->IsMisspelled(word));
  }

  Napi::Value CheckSpelling(const Napi::CallbackInfo& info) {
    Napi::Env env = info.Env();
    if (info.Length() < 1 || !info[0].IsString()) {
      throw Napi::Error::New(env, "Bad argument");
    }

    std::u16string string = info[0].As<Napi::String>().Utf16Value();

    if (string.empty()) {
      return Napi::Array::New(env);
    }

    // The extra trailing element stays 0, as before.
    std::vector<uint16_t> text(string.size() + 1);
    std::copy(string.begin(), string.end(), text.begin());

    // Make sure we have the implementation loaded.
    EnsureLoadedImplementation();

    std::vector<MisspelledRange> misspelled_ranges = impl->CheckSpelling(text.data(), text.size());
    return MisspelledRangesToArray(env, misspelled_ranges);
  }

  Napi::Value CheckSpellingAsync(const Napi::CallbackInfo& info) {
    Napi::Env env = info.Env();
    if (info.Length() < 2 || !info[0].IsString() || !info[1].IsFunction()) {
      throw Napi::Error::New(env, "Bad argument");
    }

    std::u16string string = info[0].As<Napi::String>().Utf16Value();
    std::vector<uint16_t> corpus(string.size() + 1);
    std::copy(string.begin(), string.end(), corpus.begin());

    // Make sure we have the implementation loaded.
    EnsureLoadedImplementation();

    CheckSpellingWorker* worker = new CheckSpellingWorker(
      std::move(corpus), impl, info.This().As<Napi::Object>(), info[1].As<Napi::Function>());
    worker->Queue();
    return env.Undefined();
  }

  Napi::Value Add(const Napi::CallbackInfo& info) {
    Napi::Env env = info.Env();
    if (info.Length() < 1) {
      throw Napi::Error::New(env, "Bad argument");
    }

    // Make sure we have the implementation loaded.
    EnsureLoadedImplementation();

    std::string word = ToUtf8(info[0]);
    impl->Add(word);
    return env.Undefined();
  }

  Napi::Value Remove(const Napi::CallbackInfo& info) {
    Napi::Env env = info.Env();
    if (info.Length() < 1) {
      throw Napi::Error::New(env, "Bad argument");
    }

    // Make sure we have the implementation loaded.
    EnsureLoadedImplementation();

    std::string word = ToUtf8(info[0]);
    impl->Remove(word);
    return env.Undefined();
  }

  Napi::Value GetAvailableDictionaries(const Napi::CallbackInfo& info) {
    Napi::Env env = info.Env();

    // Make sure we have the implementation loaded.
    EnsureLoadedImplementation();

    // Pre-existing quirk kept as-is: the argument is ignored (the old code shadowed `path`).
    std::string path = ".";

    std::vector<std::string> dictionaries = impl->GetAvailableDictionaries(path);

    Napi::Array result = Napi::Array::New(env, dictionaries.size());
    for (size_t i = 0; i < dictionaries.size(); ++i) {
      result.Set(static_cast<uint32_t>(i), Napi::String::New(env, dictionaries[i]));
    }
    return result;
  }

  Napi::Value GetCorrectionsForMisspelling(const Napi::CallbackInfo& info) {
    Napi::Env env = info.Env();
    if (info.Length() < 1) {
      throw Napi::Error::New(env, "Bad argument");
    }

    // Make sure we have the implementation loaded.
    EnsureLoadedImplementation();

    std::string word = ToUtf8(info[0]);
    std::vector<std::string> corrections = impl->GetCorrectionsForMisspelling(word);

    Napi::Array result = Napi::Array::New(env, corrections.size());
    for (size_t i = 0; i < corrections.size(); ++i) {
      result.Set(static_cast<uint32_t>(i), Napi::String::New(env, corrections[i]));
    }
    return result;
  }

  void EnsureLoadedImplementation() {
    if (!impl) {
      impl = SpellcheckerFactory::CreateSpellchecker(USE_SYSTEM_DEFAULTS);
    }
  }

 public:
  explicit Spellchecker(const Napi::CallbackInfo& info) : Napi::ObjectWrap<Spellchecker>(info), impl(NULL) {}

  ~Spellchecker() {
    delete impl;
  }

  static Napi::Function Init(Napi::Env env) {
    // napi_default_method = writable + configurable (like Nan::SetPrototypeMethod): lib/spellchecker.js
    // replaces prototype.checkSpellingAsync with a Promise wrapper.
    return DefineClass(env, "Spellchecker", {
      InstanceMethod("setSpellcheckerType", &Spellchecker::SetSpellcheckerType, napi_default_method),
      InstanceMethod("setDictionary", &Spellchecker::SetDictionary, napi_default_method),
      InstanceMethod("getAvailableDictionaries", &Spellchecker::GetAvailableDictionaries, napi_default_method),
      InstanceMethod("getCorrectionsForMisspelling", &Spellchecker::GetCorrectionsForMisspelling, napi_default_method),
      InstanceMethod("isMisspelled", &Spellchecker::IsMisspelled, napi_default_method),
      InstanceMethod("checkSpelling", &Spellchecker::CheckSpelling, napi_default_method),
      InstanceMethod("checkSpellingAsync", &Spellchecker::CheckSpellingAsync, napi_default_method),
      InstanceMethod("add", &Spellchecker::Add, napi_default_method),
      InstanceMethod("remove", &Spellchecker::Remove, napi_default_method),
    });
  }
};

Napi::Object Init(Napi::Env env, Napi::Object exports) {
  exports.Set("Spellchecker", Spellchecker::Init(env));
  return exports;
}

}  // namespace

NODE_API_MODULE(spellchecker, Init)
