#include "point-wrapper.h"
#include <cmath>
#include "addon-data.h"

static uint32_t number_from_js(Napi::Value value) {
  Napi::Number js_number = value.IsNumber() ? value.As<Napi::Number>() : value.ToNumber();
  double number = std::trunc(js_number.DoubleValue());
  if (std::isnan(number) || number <= 0) return 0;
  if (number >= static_cast<double>(UINT32_MAX)) return UINT32_MAX;
  return static_cast<uint32_t>(number);
}

void PointWrapper::init(Napi::Env env) {
  addon_data(env)->point_ctor = Napi::Persistent(
    Napi::Function::New(env, [](const Napi::CallbackInfo &) {}, "Point")
  );
}

Napi::Value PointWrapper::from_point(Napi::Env env, Point point) {
  Napi::Object result = addon_data(env)->point_ctor.New({});
  // `column` first: this is the property order the nan-based implementation produced.
  result.Set("column", Napi::Number::New(env, point.column));
  result.Set("row", Napi::Number::New(env, point.row));
  return result;
}

Point PointWrapper::point_from_js(Napi::Value value) {
  if (value.IsNull() || value.IsUndefined()) {
    throw Napi::TypeError::New(value.Env(), "Expected an object with 'row' and 'column' properties.");
  }
  Napi::Object object = value.IsObject() ? value.As<Napi::Object>() : value.ToObject();
  uint32_t row = number_from_js(object.Get("row"));
  uint32_t column = number_from_js(object.Get("column"));
  return Point(row, column);
}
