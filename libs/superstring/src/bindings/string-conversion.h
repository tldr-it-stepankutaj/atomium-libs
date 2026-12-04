#ifndef SUPERSTRING_STRING_CONVERSION_H
#define SUPERSTRING_STRING_CONVERSION_H

#include <napi.h>
#include <string>
#include "text.h"

namespace string_conversion {
  // Throws a JS Error (with `failure_message`) if the string cannot be created,
  // e.g. when it exceeds V8's maximum string length.
  Napi::String string_to_js(
    Napi::Env,
    const std::u16string &,
    const char *failure_message = nullptr
  );
  Napi::String string_to_js(
    Napi::Env,
    const char16_t *,
    size_t length,
    const char *failure_message = nullptr
  );
  Napi::String char_to_js(Napi::Env, uint16_t);

  // Coerces any value to a string (like String(value)) and returns its UTF-16 code units.
  std::u16string string_from_js(Napi::Value);
};

#endif // SUPERSTRING_STRING_CONVERSION_H
