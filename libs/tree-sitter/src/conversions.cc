#include "./conversions.h"
#include <cmath>
#include "./addon.h"

namespace node_tree_sitter {

static const unsigned BYTES_PER_CHARACTER = 2;

void InitConversions(Napi::Env env, Napi::Object exports) {
  AddonData *data = GetAddonData(env);
  auto buffer = Napi::ArrayBuffer::New(env, 2 * sizeof(uint32_t));
  data->point_transfer_holder = Napi::Persistent(buffer);
  data->point_transfer_buffer = static_cast<uint32_t *>(buffer.Data());
  exports.Set("pointTransferArray", Napi::Uint32Array::New(env, 2, buffer, 0));
}

void TransferPoint(Napi::Env env, const TSPoint &point) {
  uint32_t *buffer = GetAddonData(env)->point_transfer_buffer;
  buffer[0] = point.row;
  buffer[1] = point.column / 2;
}

Napi::Object RangeToJS(Napi::Env env, const TSRange &range) {
  Napi::Object result = Napi::Object::New(env);
  result.Set("startPosition", PointToJS(env, range.start_point));
  result.Set("startIndex", ByteCountToJS(env, range.start_byte));
  result.Set("endPosition", PointToJS(env, range.end_point));
  result.Set("endIndex", ByteCountToJS(env, range.end_byte));
  return result;
}

TSRange RangeFromJS(Napi::Value arg) {
  Napi::Env env = arg.Env();
  const char *message = "Range must be a {startPosition, endPosition, startIndex, endIndex} object";
  if (!arg.IsObject()) throw Napi::TypeError::New(env, message);

  Napi::Object js_range = arg.As<Napi::Object>();
  TSRange result;
  result.start_point = PointFromJS(js_range.Get("startPosition"));
  result.end_point = PointFromJS(js_range.Get("endPosition"));
  result.start_byte = ByteCountFromJS(js_range.Get("startIndex"));
  result.end_byte = ByteCountFromJS(js_range.Get("endIndex"));
  return result;
}

Napi::Object PointToJS(Napi::Env env, const TSPoint &point) {
  Napi::Object result = Napi::Object::New(env);
  result.Set("row", Napi::Number::New(env, point.row));
  result.Set("column", ByteCountToJS(env, point.column));
  return result;
}

// V8's ToNumber, but a failing coercion (Symbol, BigInt) yields NaN-like 0
// like `Nan::To<double>(...).FromMaybe(0)` did.
static double ToDoubleOrZero(Napi::Value value) {
  try {
    return value.ToNumber().DoubleValue();
  } catch (const Napi::Error &) {
    return 0;
  }
}

TSPoint PointFromJS(Napi::Value arg) {
  Napi::Env env = arg.Env();
  if (!arg.IsObject()) throw Napi::TypeError::New(env, "Point must be a {row, column} object");
  Napi::Object js_point = arg.As<Napi::Object>();

  Napi::Value js_row = js_point.Get("row");
  Napi::Value js_column = js_point.Get("column");

  uint32_t row;
  if (!std::isfinite(ToDoubleOrZero(js_row))) {
    row = UINT32_MAX;
  } else if (js_row.IsNumber()) {
    row = ToUint32(js_row);
  } else {
    throw Napi::TypeError::New(env, "Point.row must be a number");
  }

  uint32_t column;
  if (!std::isfinite(ToDoubleOrZero(js_column))) {
    column = UINT32_MAX;
  } else if (js_column.IsNumber()) {
    column = ToUint32(js_column) * BYTES_PER_CHARACTER;
  } else {
    throw Napi::TypeError::New(env, "Point.column must be a number");
  }

  return {row, column};
}

Napi::Number ByteCountToJS(Napi::Env env, uint32_t byte_count) {
  return Napi::Number::New(env, byte_count / BYTES_PER_CHARACTER);
}

uint32_t ByteCountFromJS(Napi::Value arg) {
  if (!arg.IsNumber()) throw Napi::TypeError::New(arg.Env(), "Character index must be a number");
  return ToUint32(arg) * BYTES_PER_CHARACTER;
}

}  // namespace node_tree_sitter
