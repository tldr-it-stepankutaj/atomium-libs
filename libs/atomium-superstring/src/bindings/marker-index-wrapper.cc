#include "marker-index-wrapper.h"
#include <unordered_map>
#include "addon-data.h"
#include "marker-index.h"
#include "number-conversion.h"
#include "point-wrapper.h"
#include "range.h"

using std::unordered_map;
using number_conversion::uint32_from_js;

static unsigned seed_from_js(const Napi::CallbackInfo &info) {
  return info.Length() > 0 ? uint32_from_js(info[0]) : 0u;
}

MarkerIndexWrapper::MarkerIndexWrapper(const Napi::CallbackInfo &info) :
  Napi::ObjectWrap<MarkerIndexWrapper>(info),
  marker_index{seed_from_js(info)} {}

void MarkerIndexWrapper::init(Napi::Env env, Napi::Object exports) {
  Napi::Function constructor = DefineClass(env, "MarkerIndex", {
    InstanceMethod<&MarkerIndexWrapper::delete_>("delete", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::generate_random_number>("generateRandomNumber", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::insert>("insert", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::set_exclusive>("setExclusive", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::remove>("remove", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::has>("has", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::splice>("splice", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::get_start>("getStart", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::get_end>("getEnd", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::get_range>("getRange", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::compare>("compare", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::find_intersecting>("findIntersecting", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::find_containing>("findContaining", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::find_contained_in>("findContainedIn", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::find_starting_in>("findStartingIn", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::find_starting_at>("findStartingAt", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::find_ending_in>("findEndingIn", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::find_ending_at>("findEndingAt", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::find_boundaries_after>("findBoundariesAfter", napi_default_method),
    InstanceMethod<&MarkerIndexWrapper::dump>("dump", napi_default_method),
  });
  addon_data(env)->marker_index_ctor = Napi::Persistent(constructor);
  exports.Set("MarkerIndex", constructor);
}

MarkerIndex *MarkerIndexWrapper::from_js(Napi::Value value) {
  if (!value.IsObject()) return nullptr;
  Napi::Env env = value.Env();
  Napi::Object object = value.As<Napi::Object>();
  if (!object.InstanceOf(addon_data(env)->marker_index_ctor.Value())) return nullptr;
  return &Unwrap(object)->marker_index;
}

void MarkerIndexWrapper::delete_(const Napi::CallbackInfo &) {}

Napi::Value MarkerIndexWrapper::generate_random_number(const Napi::CallbackInfo &info) {
  int random = marker_index.generate_random_number();
  return Napi::Number::New(info.Env(), random);
}

// Builds `new Set([...ids])`: one native call per id would be much slower than
// letting V8 consume a plain array.
Napi::Value MarkerIndexWrapper::marker_ids_set_to_js(Napi::Env env, const MarkerIndex::MarkerIdSet &marker_ids) {
  Napi::Array array = Napi::Array::New(env, marker_ids.size());
  uint32_t i = 0;
  for (MarkerIndex::MarkerId id : marker_ids) {
    array.Set(i++, Napi::Number::New(env, id));
  }
  return addon_data(env)->set_ctor.New({array});
}

Napi::Array MarkerIndexWrapper::marker_ids_vector_to_js(Napi::Env env, const std::vector<MarkerIndex::MarkerId> &marker_ids) {
  Napi::Array js_array = Napi::Array::New(env, marker_ids.size());
  for (size_t i = 0; i < marker_ids.size(); i++) {
    js_array.Set(static_cast<uint32_t>(i), Napi::Number::New(env, marker_ids[i]));
  }
  return js_array;
}

void MarkerIndexWrapper::insert(const Napi::CallbackInfo &info) {
  MarkerIndex::MarkerId id = uint32_from_js(info[0]);
  Point start = PointWrapper::point_from_js(info[1]);
  Point end = PointWrapper::point_from_js(info[2]);
  marker_index.insert(id, start, end);
}

void MarkerIndexWrapper::set_exclusive(const Napi::CallbackInfo &info) {
  MarkerIndex::MarkerId id = uint32_from_js(info[0]);
  bool exclusive = info[1].ToBoolean().Value();
  marker_index.set_exclusive(id, exclusive);
}

void MarkerIndexWrapper::remove(const Napi::CallbackInfo &info) {
  marker_index.remove(uint32_from_js(info[0]));
}

Napi::Value MarkerIndexWrapper::has(const Napi::CallbackInfo &info) {
  bool result = marker_index.has(uint32_from_js(info[0]));
  return Napi::Boolean::New(info.Env(), result);
}

Napi::Value MarkerIndexWrapper::splice(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  Point start = PointWrapper::point_from_js(info[0]);
  Point old_extent = PointWrapper::point_from_js(info[1]);
  Point new_extent = PointWrapper::point_from_js(info[2]);
  MarkerIndex::SpliceResult result = marker_index.splice(start, old_extent, new_extent);

  Napi::Object invalidated = Napi::Object::New(env);
  invalidated.Set("touch", marker_ids_set_to_js(env, result.touch));
  invalidated.Set("inside", marker_ids_set_to_js(env, result.inside));
  invalidated.Set("overlap", marker_ids_set_to_js(env, result.overlap));
  invalidated.Set("surround", marker_ids_set_to_js(env, result.surround));
  return invalidated;
}

Napi::Value MarkerIndexWrapper::get_start(const Napi::CallbackInfo &info) {
  Point result = marker_index.get_start(uint32_from_js(info[0]));
  return PointWrapper::from_point(info.Env(), result);
}

Napi::Value MarkerIndexWrapper::get_end(const Napi::CallbackInfo &info) {
  Point result = marker_index.get_end(uint32_from_js(info[0]));
  return PointWrapper::from_point(info.Env(), result);
}

Napi::Value MarkerIndexWrapper::get_range(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  Range range = marker_index.get_range(uint32_from_js(info[0]));
  Napi::Object result = Napi::Object::New(env);
  result.Set("start", PointWrapper::from_point(env, range.start));
  result.Set("end", PointWrapper::from_point(env, range.end));
  return result;
}

Napi::Value MarkerIndexWrapper::compare(const Napi::CallbackInfo &info) {
  MarkerIndex::MarkerId id1 = uint32_from_js(info[0]);
  MarkerIndex::MarkerId id2 = uint32_from_js(info[1]);
  return Napi::Number::New(info.Env(), marker_index.compare(id1, id2));
}

Napi::Value MarkerIndexWrapper::find_intersecting(const Napi::CallbackInfo &info) {
  Point start = PointWrapper::point_from_js(info[0]);
  Point end = PointWrapper::point_from_js(info[1]);
  return marker_ids_set_to_js(info.Env(), marker_index.find_intersecting(start, end));
}

Napi::Value MarkerIndexWrapper::find_containing(const Napi::CallbackInfo &info) {
  Point start = PointWrapper::point_from_js(info[0]);
  Point end = PointWrapper::point_from_js(info[1]);
  return marker_ids_set_to_js(info.Env(), marker_index.find_containing(start, end));
}

Napi::Value MarkerIndexWrapper::find_contained_in(const Napi::CallbackInfo &info) {
  Point start = PointWrapper::point_from_js(info[0]);
  Point end = PointWrapper::point_from_js(info[1]);
  return marker_ids_set_to_js(info.Env(), marker_index.find_contained_in(start, end));
}

Napi::Value MarkerIndexWrapper::find_starting_in(const Napi::CallbackInfo &info) {
  Point start = PointWrapper::point_from_js(info[0]);
  Point end = PointWrapper::point_from_js(info[1]);
  return marker_ids_set_to_js(info.Env(), marker_index.find_starting_in(start, end));
}

Napi::Value MarkerIndexWrapper::find_starting_at(const Napi::CallbackInfo &info) {
  Point position = PointWrapper::point_from_js(info[0]);
  return marker_ids_set_to_js(info.Env(), marker_index.find_starting_at(position));
}

Napi::Value MarkerIndexWrapper::find_ending_in(const Napi::CallbackInfo &info) {
  Point start = PointWrapper::point_from_js(info[0]);
  Point end = PointWrapper::point_from_js(info[1]);
  return marker_ids_set_to_js(info.Env(), marker_index.find_ending_in(start, end));
}

Napi::Value MarkerIndexWrapper::find_ending_at(const Napi::CallbackInfo &info) {
  Point position = PointWrapper::point_from_js(info[0]);
  return marker_ids_set_to_js(info.Env(), marker_index.find_ending_at(position));
}

Napi::Value MarkerIndexWrapper::find_boundaries_after(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  Point start = PointWrapper::point_from_js(info[0]);
  size_t max_count = uint32_from_js(info[1]);

  MarkerIndex::BoundaryQueryResult result = marker_index.find_boundaries_after(start, max_count);
  Napi::Object js_result = Napi::Object::New(env);
  js_result.Set("containingStart", marker_ids_vector_to_js(env, result.containing_start));

  Napi::Array js_boundaries = Napi::Array::New(env, result.boundaries.size());
  for (size_t i = 0; i < result.boundaries.size(); i++) {
    const MarkerIndex::Boundary &boundary = result.boundaries[i];
    Napi::Object js_boundary = Napi::Object::New(env);
    js_boundary.Set("position", PointWrapper::from_point(env, boundary.position));
    js_boundary.Set("starting", marker_ids_set_to_js(env, boundary.starting));
    js_boundary.Set("ending", marker_ids_set_to_js(env, boundary.ending));
    js_boundaries.Set(static_cast<uint32_t>(i), js_boundary);
  }
  js_result.Set("boundaries", js_boundaries);
  return js_result;
}

Napi::Value MarkerIndexWrapper::dump(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  unordered_map<MarkerIndex::MarkerId, Range> snapshot = marker_index.dump();
  Napi::Object result = Napi::Object::New(env);
  for (auto &pair : snapshot) {
    Napi::Object range = Napi::Object::New(env);
    range.Set("start", PointWrapper::from_point(env, pair.second.start));
    range.Set("end", PointWrapper::from_point(env, pair.second.end));
    result.Set(Napi::Number::New(env, pair.first), range);
  }
  return result;
}
