// N-API binding (node-addon-api). ABI-stable: one binary works for every Node / Electron version.
#include <napi.h>

#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "MatcherBase.h"

namespace {

bool bool_property(const Napi::Object &object, const char *name) {
  Napi::Value value = object.Get(name);
  return value.ToBoolean().Value();
}

// Mirrors the old nan behavior: a missing / non-numeric property counts as 0.
size_t size_property(const Napi::Object &object, const char *name) {
  Napi::Value value = object.Get(name);
  if (!value.IsNumber()) return 0;
  double number = value.As<Napi::Number>().DoubleValue();
  return number > 0 ? static_cast<size_t>(number) : 0;
}

std::string string_property(const Napi::Object &object, const char *name) {
  Napi::Value value = object.Get(name);
  if (value.IsNull() || value.IsUndefined()) return std::string();
  if (!value.IsString()) {
    throw Napi::TypeError::New(object.Env(), std::string("property ") + name + " must be a string");
  }
  return value.As<Napi::String>().Utf8Value();
}

uint32_t id_at(const Napi::Array &ids, uint32_t i, const char *message) {
  Napi::Value value = ids.Get(i);
  if (!value.IsNumber()) throw Napi::TypeError::New(ids.Env(), message);
  double number = value.As<Napi::Number>().DoubleValue();
  if (number < 0 || number > 4294967295.0 || number != static_cast<double>(static_cast<uint32_t>(number))) {
    throw Napi::TypeError::New(ids.Env(), message);
  }
  return static_cast<uint32_t>(number);
}

class Matcher : public Napi::ObjectWrap<Matcher> {
public:
  static Napi::Function Init(Napi::Env env) {
    return DefineClass(env, "Matcher", {
      InstanceMethod("match", &Matcher::Match),
      InstanceMethod("addCandidates", &Matcher::AddCandidates),
      InstanceMethod("removeCandidates", &Matcher::RemoveCandidates),
      InstanceMethod("setCandidates", &Matcher::SetCandidates),
    });
  }

  explicit Matcher(const Napi::CallbackInfo &info) : Napi::ObjectWrap<Matcher>(info) {
    AddCandidates(info);
  }

private:
  Napi::Value Match(const Napi::CallbackInfo &info) {
    Napi::Env env = info.Env();
    if (info.Length() < 1) throw Napi::TypeError::New(env, "Wrong number of arguments");
    if (!info[0].IsString()) throw Napi::TypeError::New(env, "First argument should be a query string");
    std::string query = info[0].As<Napi::String>().Utf8Value();

    MatcherOptions options;
    if (info.Length() > 1 && !info[1].IsUndefined() && !info[1].IsNull()) {
      if (!info[1].IsObject()) throw Napi::TypeError::New(env, "Second argument should be an options object");
      Napi::Object o = info[1].As<Napi::Object>();
      options.case_sensitive = bool_property(o, "caseSensitive");
      options.smart_case = bool_property(o, "smartCase");
      options.num_threads = size_property(o, "numThreads");
      options.max_results = size_property(o, "maxResults");
      options.max_gap = size_property(o, "maxGap");
      options.record_match_indexes = bool_property(o, "recordMatchIndexes");
      options.root_path = string_property(o, "rootPath");
    }

    std::vector<MatchResult> matches = impl_.findMatches(query, options);
    Napi::Array result = Napi::Array::New(env, matches.size());
    uint32_t n = 0;
    for (const auto &match : matches) {
      Napi::Object obj = Napi::Object::New(env);
      obj.Set("id", Napi::Number::New(env, match.id));
      obj.Set("score", Napi::Number::New(env, match.score));
      obj.Set("value", Napi::String::New(env, *match.value));
      if (match.matchIndexes != nullptr) {
        Napi::Array indexes = Napi::Array::New(env, match.matchIndexes->size());
        for (size_t i = 0; i < match.matchIndexes->size(); i++) {
          indexes.Set(static_cast<uint32_t>(i), Napi::Number::New(env, match.matchIndexes->at(i)));
        }
        obj.Set("matchIndexes", indexes);
      }
      result.Set(n++, obj);
    }
    return result;
  }

  Napi::Value AddCandidates(const Napi::CallbackInfo &info) {
    Napi::Env env = info.Env();
    if (info.Length() > 0) {
      if (!info[0].IsArray()) throw Napi::TypeError::New(env, "Expected an array of unsigned 32-bit integer ids as the first argument");
      if (info.Length() < 2 || !info[1].IsArray()) throw Napi::TypeError::New(env, "Expected an array of strings as the second argument");
      Napi::Array ids = info[0].As<Napi::Array>();
      Napi::Array values = info[1].As<Napi::Array>();
      if (ids.Length() != values.Length()) {
        throw Napi::TypeError::New(env, "Expected ids array and values array to have the same length");
      }

      // Random permutation so that candidates are shuffled (spreads work evenly over threads).
      std::vector<uint32_t> indexes(ids.Length());
      for (uint32_t i = 0; i < indexes.size(); i++) {
        indexes[i] = i;
        if (i > 0) std::swap(indexes[rand() % i], indexes[i]);
      }
      impl_.reserve(impl_.size() + ids.Length());
      for (uint32_t i : indexes) {
        uint32_t id = id_at(ids, i, "Expected first array to only contain unsigned 32-bit integer ids");
        Napi::Value value = values.Get(i);
        if (!value.IsString()) throw Napi::TypeError::New(env, "Expected second array to only contain strings");
        impl_.addCandidate(id, value.As<Napi::String>().Utf8Value());
      }
    }
    return env.Undefined();
  }

  Napi::Value RemoveCandidates(const Napi::CallbackInfo &info) {
    Napi::Env env = info.Env();
    if (info.Length() > 0) {
      if (!info[0].IsArray()) throw Napi::TypeError::New(env, "Expected an array of unsigned 32-bit integer ids");
      Napi::Array ids = info[0].As<Napi::Array>();
      for (uint32_t i = 0; i < ids.Length(); i++) {
        impl_.removeCandidate(id_at(ids, i, "Expected array to only contain unsigned 32-bit integer ids"));
      }
    }
    return env.Undefined();
  }

  Napi::Value SetCandidates(const Napi::CallbackInfo &info) {
    impl_.clear();
    return AddCandidates(info);
  }

  MatcherBase impl_;
};

Napi::Object Init(Napi::Env env, Napi::Object exports) {
  exports.Set("Matcher", Matcher::Init(env));
  return exports;
}

}  // namespace

NODE_API_MODULE(fuzzy_native, Init)
