#include "./language.h"
#include <string>
#include <vector>
#include "./addon.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace node_tree_sitter {
namespace language_methods {

// "tree-sitter", "language" hashed with BLAKE2 (same tag as grammars built
// with node-addon-api, e.g. tree-sitter-rust >= 0.21).
static const napi_type_tag LANGUAGE_TYPE_TAG = {0x8AF2E5212AD58ABF, 0xD5006CAD83ABBA16};

static bool ExternalLanguage(Napi::Value value, const TSLanguage **result) {
  if (!value.IsExternal()) return false;
  Napi::External<void> external = value.As<Napi::External<void>>();
  if (!external.CheckTypeTag(&LANGUAGE_TYPE_TAG)) return false;
  *result = static_cast<const TSLanguage *>(external.Data());
  return *result != nullptr;
}

static const TSLanguage *CheckVersion(Napi::Env env, const TSLanguage *language) {
  uint16_t version = ts_language_version(language);
  if (
    version < TREE_SITTER_MIN_COMPATIBLE_LANGUAGE_VERSION ||
    version > TREE_SITTER_LANGUAGE_VERSION
  ) {
    std::string message =
      "Incompatible language version. Compatible range: " +
      std::to_string(TREE_SITTER_MIN_COMPATIBLE_LANGUAGE_VERSION) + " - " +
      std::to_string(TREE_SITTER_LANGUAGE_VERSION) + ". Got: " +
      std::to_string(version);
    throw Napi::RangeError::New(env, message);
  }
  return language;
}

const TSLanguage *UnwrapLanguage(Napi::Value value) {
  Napi::Env env = value.Env();
  const TSLanguage *language = nullptr;

  if (ExternalLanguage(value, &language)) return CheckVersion(env, language);

  if (value.IsObject()) {
    Napi::Object object = value.As<Napi::Object>();
    if (ExternalLanguage(object.Get("language"), &language)) {
      return CheckVersion(env, language);
    }

    AddonData *data = GetAddonData(env);
    if (!data->language_resolver.IsEmpty()) {
      Napi::Value resolved = data->language_resolver.Call({value});
      if (ExternalLanguage(resolved, &language)) return CheckVersion(env, language);
    }
  }

  throw Napi::TypeError::New(env, "Invalid language object");
}

// languageFromLibrary(path, [symbolNames]) -> tagged external | null
// Looks up `tree_sitter_<name>()` in an already loaded grammar binary (a nan
// grammar that keeps the TSLanguage* in a V8 internal field, which N-API
// cannot read).
static Napi::Value LanguageFromLibrary(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  if (info.Length() < 2 || !info[0].IsString() || !info[1].IsArray()) {
    throw Napi::TypeError::New(env, "Expected (path, symbolNames)");
  }

  typedef const TSLanguage *(*LanguageFn)();
  Napi::Array names = info[1].As<Napi::Array>();

#ifdef _WIN32
  std::u16string path = info[0].As<Napi::String>().Utf16Value();
  HMODULE handle = LoadLibraryW(reinterpret_cast<const wchar_t *>(path.c_str()));
  if (!handle) return env.Null();
#else
  std::string path = info[0].As<Napi::String>().Utf8Value();
  // The binary is already loaded by `require`; this only bumps its refcount.
  void *handle = dlopen(path.c_str(), RTLD_LAZY | RTLD_LOCAL);
  if (!handle) return env.Null();
#endif

  for (uint32_t i = 0; i < names.Length(); i++) {
    Napi::Value name_value = names.Get(i);
    if (!name_value.IsString()) continue;
    std::string name = name_value.As<Napi::String>().Utf8Value();
#ifdef _WIN32
    void *symbol = reinterpret_cast<void *>(GetProcAddress(handle, name.c_str()));
#else
    void *symbol = dlsym(handle, name.c_str());
#endif
    if (symbol) {
      const TSLanguage *language = reinterpret_cast<LanguageFn>(symbol)();
      if (!language) continue;
      auto external = Napi::External<void>::New(env, const_cast<TSLanguage *>(language));
      external.TypeTag(&LANGUAGE_TYPE_TAG);
      return external;
    }
  }
  return env.Null();
}

static Napi::Value SetLanguageResolver(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  if (info.Length() < 1 || !info[0].IsFunction()) {
    throw Napi::TypeError::New(env, "Resolver must be a function");
  }
  GetAddonData(env)->language_resolver = Napi::Persistent(info[0].As<Napi::Function>());
  return env.Undefined();
}

static Napi::Value GetNodeTypeNamesById(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  const TSLanguage *language = UnwrapLanguage(info[0]);

  uint32_t length = ts_language_symbol_count(language);
  Napi::Array result = Napi::Array::New(env, length);
  for (uint32_t i = 0; i < length; i++) {
    const char *name = ts_language_symbol_name(language, i);
    TSSymbolType type = ts_language_symbol_type(language, i);
    if (type == TSSymbolTypeRegular) {
      result.Set(i, Napi::String::New(env, name));
    } else {
      result.Set(i, env.Null());
    }
  }
  return result;
}

static Napi::Value GetNodeFieldNamesById(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  const TSLanguage *language = UnwrapLanguage(info[0]);

  uint32_t length = ts_language_field_count(language);
  Napi::Array result = Napi::Array::New(env, length + 1);
  for (uint32_t i = 0; i < length + 1; i++) {
    const char *name = ts_language_field_name_for_id(language, i);
    if (name) {
      result.Set(i, Napi::String::New(env, name));
    } else {
      result.Set(i, env.Null());
    }
  }
  return result;
}

void Init(Napi::Env env, Napi::Object exports) {
  exports.Set("getNodeTypeNamesById", Napi::Function::New(env, GetNodeTypeNamesById, "getNodeTypeNamesById"));
  exports.Set("getNodeFieldNamesById", Napi::Function::New(env, GetNodeFieldNamesById, "getNodeFieldNamesById"));
  exports.Set("_languageFromLibrary", Napi::Function::New(env, LanguageFromLibrary, "_languageFromLibrary"));
  exports.Set("_setLanguageResolver", Napi::Function::New(env, SetLanguageResolver, "_setLanguageResolver"));
}

}  // namespace language_methods
}  // namespace node_tree_sitter
