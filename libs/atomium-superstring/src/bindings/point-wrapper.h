#ifndef SUPERSTRING_POINT_WRAPPER_H
#define SUPERSTRING_POINT_WRAPPER_H

#include <napi.h>
#include "point.h"

// A Point is exposed to JS as an object of class `Point` with own, enumerable
// `row` and `column` properties.
class PointWrapper {
public:
  static void init(Napi::Env);
  static Napi::Value from_point(Napi::Env, Point);
  // Throws a TypeError if the value is null/undefined.
  static Point point_from_js(Napi::Value);
};

#endif // SUPERSTRING_POINT_WRAPPER_H
