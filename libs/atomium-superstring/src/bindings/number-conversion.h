#ifndef SUPERSTRING_NUMBER_CONVERSION_H
#define SUPERSTRING_NUMBER_CONVERSION_H

#include <napi.h>
#include <cmath>
#include <cstdint>

namespace number_conversion {
  // ECMAScript ToUint32 (non-finite values become 0, out-of-range values wrap).
  inline uint32_t uint32_from_js(Napi::Value value) {
    Napi::Number number = value.IsNumber() ? value.As<Napi::Number>() : value.ToNumber();
    return number.Uint32Value();
  }

  // Saturating ToInteger, like v8::Value::IntegerValue (NaN becomes 0).
  inline int64_t int64_from_js(Napi::Value value) {
    Napi::Number number = value.IsNumber() ? value.As<Napi::Number>() : value.ToNumber();
    double d = number.DoubleValue();
    if (std::isnan(d)) return 0;
    if (d >= 9223372036854775807.0) return INT64_MAX;
    if (d <= -9223372036854775808.0) return INT64_MIN;
    return static_cast<int64_t>(d);
  }
}

#endif // SUPERSTRING_NUMBER_CONVERSION_H
