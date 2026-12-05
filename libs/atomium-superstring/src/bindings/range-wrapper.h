#ifndef SUPERSTRING_RANGE_WRAPPER_H
#define SUPERSTRING_RANGE_WRAPPER_H

#include <napi.h>
#include "point.h"
#include "range.h"

// A Range is exposed to JS as an object of class `Range` with own, enumerable
// `start` and `end` Points.
class RangeWrapper {
public:
  static void init(Napi::Env);
  static Napi::Value from_range(Napi::Env, Range);
  // Throws a TypeError if the value is not an object with valid `start`/`end`.
  static Range range_from_js(Napi::Value);
};

#endif // SUPERSTRING_RANGE_WRAPPER_H
