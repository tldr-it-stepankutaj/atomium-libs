#include "string-conversion.h"

using std::u16string;

u16string string_conversion::string_from_js(Napi::Value value) {
  Napi::String string = value.IsString() ? value.As<Napi::String>() : value.ToString();
  napi_env env = string.Env();

  size_t length = 0;
  napi_status status = napi_get_value_string_utf16(env, string, nullptr, 0, &length);
  if (status != napi_ok) throw Napi::Error::New(env, "Expected a string.");

  // napi always writes a null terminator, so reserve room for it and drop it afterwards.
  u16string result;
  result.resize(length + 1);
  size_t copied = 0;
  status = napi_get_value_string_utf16(env, string, &result[0], length + 1, &copied);
  if (status != napi_ok) throw Napi::Error::New(env, "Expected a string.");
  result.resize(copied);
  return result;
}

Napi::String string_conversion::string_to_js(
  Napi::Env env,
  const char16_t *data,
  size_t length,
  const char *failure_message
) {
  napi_value result;
  napi_status status = napi_create_string_utf16(env, data, length, &result);
  if (status != napi_ok) {
    bool pending = false;
    napi_is_exception_pending(env, &pending);
    if (pending) {
      napi_value ignored;
      napi_get_and_clear_last_exception(env, &ignored);
    }
    if (!failure_message) failure_message = "Couldn't convert text to a String";
    throw Napi::Error::New(env, failure_message);
  }
  return Napi::String(env, result);
}

Napi::String string_conversion::string_to_js(
  Napi::Env env,
  const u16string &text,
  const char *failure_message
) {
  return string_to_js(env, text.data(), text.size(), failure_message);
}

Napi::String string_conversion::char_to_js(Napi::Env env, uint16_t c) {
  char16_t character = static_cast<char16_t>(c);
  return string_to_js(env, &character, 1, "Couldn't convert character to a String");
}
