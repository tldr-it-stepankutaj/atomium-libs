#include "range-wrapper.h"
#include "addon-data.h"
#include "point-wrapper.h"

void RangeWrapper::init(Napi::Env env) {
  addon_data(env)->range_ctor = Napi::Persistent(
    Napi::Function::New(env, [](const Napi::CallbackInfo &) {}, "Range")
  );
}

Napi::Value RangeWrapper::from_range(Napi::Env env, Range range) {
  Napi::Object result = addon_data(env)->range_ctor.New({});
  result.Set("start", PointWrapper::from_point(env, range.start));
  result.Set("end", PointWrapper::from_point(env, range.end));
  return result;
}

Range RangeWrapper::range_from_js(Napi::Value value) {
  Napi::Env env = value.Env();
  if (value.IsNull() || value.IsUndefined()) {
    throw Napi::TypeError::New(env, "Expected an object with 'start' and 'end' properties.");
  }
  Napi::Object object = value.IsObject() ? value.As<Napi::Object>() : value.ToObject();
  try {
    Point start = PointWrapper::point_from_js(object.Get("start"));
    Point end = PointWrapper::point_from_js(object.Get("end"));
    return Range{start, end};
  } catch (const Napi::Error &) {
    throw Napi::TypeError::New(env, "Expected an object with 'start' and 'end' properties.");
  }
}
