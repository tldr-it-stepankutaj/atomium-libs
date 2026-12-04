#include "patch-wrapper.h"
#include <memory>
#include <sstream>
#include <vector>
#include "addon-data.h"
#include "point-wrapper.h"
#include "string-conversion.h"

using std::move;
using std::vector;
using std::u16string;

static const char *InvalidSpliceMessage = "Patch does not apply";

// Hands a native Patch/Change to the JS constructor when native code
// instantiates the class (a thread-local because JS runs on one thread per
// environment, and the constructor consumes the slot synchronously).
static thread_local Patch *pending_patch = nullptr;
static thread_local const Patch::Change *pending_change = nullptr;

// A Change is an object of class `Change` with own, enumerable properties
// (newEnd, oldEnd, newStart, oldStart, and newText/oldText when known), as the
// nan-based implementation exposed them. The native struct is kept so that
// `toString` can print it.
class ChangeWrapper : public Napi::ObjectWrap<ChangeWrapper> {
 public:
  static void init(Napi::Env env) {
    Napi::Function constructor = DefineClass(env, "Change", {
      InstanceMethod<&ChangeWrapper::to_string>("toString", napi_default_method),
    });
    addon_data(env)->change_ctor = Napi::Persistent(constructor);
  }

  static Napi::Value FromChange(Napi::Env env, const Patch::Change &change) {
    pending_change = &change;
    Napi::Object result;
    try {
      result = addon_data(env)->change_ctor.New({});
    } catch (...) {
      pending_change = nullptr;
      throw;
    }
    result.Set("newEnd", PointWrapper::from_point(env, change.new_end));
    result.Set("oldEnd", PointWrapper::from_point(env, change.old_end));
    result.Set("newStart", PointWrapper::from_point(env, change.new_start));
    result.Set("oldStart", PointWrapper::from_point(env, change.old_start));
    if (change.new_text) {
      result.Set("newText", string_conversion::string_to_js(env, change.new_text->content));
    }
    if (change.old_text) {
      result.Set("oldText", string_conversion::string_to_js(env, change.old_text->content));
    }
    return result;
  }

  explicit ChangeWrapper(const Napi::CallbackInfo &info) :
    Napi::ObjectWrap<ChangeWrapper>(info) {
    if (pending_change) {
      change = *pending_change;
      pending_change = nullptr;
    }
  }

 private:
  Napi::Value to_string(const Napi::CallbackInfo &info) {
    std::stringstream result;
    result << change;
    return Napi::String::New(info.Env(), result.str());
  }

  Patch::Change change{};
};

void PatchWrapper::init(Napi::Env env, Napi::Object exports) {
  ChangeWrapper::init(env);

  Napi::Function constructor = DefineClass(env, "Patch", {
    StaticMethod<&PatchWrapper::deserialize>("deserialize", napi_default_method),
    StaticMethod<&PatchWrapper::compose>("compose", napi_default_method),
    InstanceMethod<&PatchWrapper::delete_>("delete", napi_default_method),
    InstanceMethod<&PatchWrapper::splice>("splice", napi_default_method),
    InstanceMethod<&PatchWrapper::splice_old>("spliceOld", napi_default_method),
    InstanceMethod<&PatchWrapper::copy>("copy", napi_default_method),
    InstanceMethod<&PatchWrapper::invert>("invert", napi_default_method),
    InstanceMethod<&PatchWrapper::get_changes>("getChanges", napi_default_method),
    InstanceMethod<&PatchWrapper::get_changes_in_old_range>("getChangesInOldRange", napi_default_method),
    InstanceMethod<&PatchWrapper::get_changes_in_new_range>("getChangesInNewRange", napi_default_method),
    InstanceMethod<&PatchWrapper::change_for_old_position>("changeForOldPosition", napi_default_method),
    InstanceMethod<&PatchWrapper::change_for_new_position>("changeForNewPosition", napi_default_method),
    InstanceMethod<&PatchWrapper::serialize>("serialize", napi_default_method),
    InstanceMethod<&PatchWrapper::get_dot_graph>("getDotGraph", napi_default_method),
    InstanceMethod<&PatchWrapper::get_json>("getJSON", napi_default_method),
    InstanceMethod<&PatchWrapper::rebalance>("rebalance", napi_default_method),
    InstanceMethod<&PatchWrapper::get_change_count>("getChangeCount", napi_default_method),
    InstanceMethod<&PatchWrapper::get_bounds>("getBounds", napi_default_method),
  });
  addon_data(env)->patch_ctor = Napi::Persistent(constructor);
  exports.Set("Patch", constructor);
}

static Patch construct_patch(const Napi::CallbackInfo &info) {
  if (pending_patch) {
    Patch patch{std::move(*pending_patch)};
    pending_patch = nullptr;
    return patch;
  }

  bool merges_adjacent_changes = true;
  if (info.Length() > 0 && !info[0].IsNull() && !info[0].IsUndefined()) {
    Napi::Object options = info[0].IsObject() ? info[0].As<Napi::Object>() : info[0].ToObject();
    merges_adjacent_changes = options.Get("mergeAdjacentChanges").ToBoolean().Value();
  }
  return Patch{merges_adjacent_changes};
}

PatchWrapper::PatchWrapper(const Napi::CallbackInfo &info) :
  Napi::ObjectWrap<PatchWrapper>(info),
  patch{construct_patch(info)} {}

Napi::Value PatchWrapper::from_patch(Napi::Env env, Patch &&patch) {
  pending_patch = &patch;
  try {
    return addon_data(env)->patch_ctor.New({});
  } catch (...) {
    pending_patch = nullptr;
    throw;
  }
}

void PatchWrapper::delete_(const Napi::CallbackInfo &) {}

void PatchWrapper::splice(const Napi::CallbackInfo &info) {
  Point start = PointWrapper::point_from_js(info[0]);
  Point deletion_extent = PointWrapper::point_from_js(info[1]);
  Point insertion_extent = PointWrapper::point_from_js(info[2]);

  optional<Text> deleted_text;
  optional<Text> inserted_text;

  if (info.Length() >= 4) {
    deleted_text = Text{string_conversion::string_from_js(info[3])};
  }

  if (info.Length() >= 5) {
    inserted_text = Text{string_conversion::string_from_js(info[4])};
  }

  if (!patch.splice(
    start,
    deletion_extent,
    insertion_extent,
    std::move(deleted_text),
    std::move(inserted_text)
  )) {
    throw Napi::Error::New(info.Env(), InvalidSpliceMessage);
  }
}

void PatchWrapper::splice_old(const Napi::CallbackInfo &info) {
  Point start = PointWrapper::point_from_js(info[0]);
  Point deletion_extent = PointWrapper::point_from_js(info[1]);
  Point insertion_extent = PointWrapper::point_from_js(info[2]);
  patch.splice_old(start, deletion_extent, insertion_extent);
}

Napi::Value PatchWrapper::copy(const Napi::CallbackInfo &info) {
  return from_patch(info.Env(), patch.copy());
}

Napi::Value PatchWrapper::invert(const Napi::CallbackInfo &info) {
  return from_patch(info.Env(), patch.invert());
}

Napi::Value PatchWrapper::get_changes(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  Napi::Array js_result = Napi::Array::New(env);

  uint32_t i = 0;
  for (auto change : patch.get_changes()) {
    js_result.Set(i++, ChangeWrapper::FromChange(env, change));
  }

  return js_result;
}

Napi::Value PatchWrapper::get_changes_in_old_range(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  Point start = PointWrapper::point_from_js(info[0]);
  Point end = PointWrapper::point_from_js(info[1]);

  Napi::Array js_result = Napi::Array::New(env);
  uint32_t i = 0;
  for (auto change : patch.grab_changes_in_old_range(start, end)) {
    js_result.Set(i++, ChangeWrapper::FromChange(env, change));
  }
  return js_result;
}

Napi::Value PatchWrapper::get_changes_in_new_range(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  Point start = PointWrapper::point_from_js(info[0]);
  Point end = PointWrapper::point_from_js(info[1]);

  Napi::Array js_result = Napi::Array::New(env);
  uint32_t i = 0;
  for (auto change : patch.grab_changes_in_new_range(start, end)) {
    js_result.Set(i++, ChangeWrapper::FromChange(env, change));
  }
  return js_result;
}

Napi::Value PatchWrapper::change_for_old_position(const Napi::CallbackInfo &info) {
  Point start = PointWrapper::point_from_js(info[0]);
  auto change = patch.grab_change_starting_before_old_position(start);
  if (change) return ChangeWrapper::FromChange(info.Env(), *change);
  return info.Env().Undefined();
}

Napi::Value PatchWrapper::change_for_new_position(const Napi::CallbackInfo &info) {
  Point start = PointWrapper::point_from_js(info[0]);
  auto change = patch.grab_change_starting_before_new_position(start);
  if (change) return ChangeWrapper::FromChange(info.Env(), *change);
  return info.Env().Undefined();
}

Napi::Value PatchWrapper::serialize(const Napi::CallbackInfo &info) {
  vector<uint8_t> output;
  Serializer serializer(output);
  patch.serialize(serializer);
  return Napi::Buffer<uint8_t>::Copy(info.Env(), output.data(), output.size());
}

Napi::Value PatchWrapper::deserialize(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  if (!is_uint8_array(info[0])) return env.Undefined();

  auto array = info[0].As<Napi::Uint8Array>();
  const uint8_t *data = array.Data();
  vector<uint8_t> input(data, data + array.ByteLength());
  Deserializer deserializer(input);
  return from_patch(env, Patch{deserializer});
}

Napi::Value PatchWrapper::compose(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  if (!info[0].IsArray()) {
    throw Napi::TypeError::New(env, "Compose requires an array of patches");
  }

  Napi::Array js_patches = info[0].As<Napi::Array>();
  Napi::Function patch_constructor = addon_data(env)->patch_ctor.Value();

  Patch combination;
  bool left_to_right = true;
  for (uint32_t i = 0, n = js_patches.Length(); i < n; i++) {
    Napi::Value js_value = js_patches.Get(i);
    if (!js_value.IsObject() ||
        !js_value.As<Napi::Object>().InstanceOf(patch_constructor)) {
      throw Napi::TypeError::New(env, "Patch.compose must be called with an array of patches");
    }

    Patch &other = Unwrap(js_value.As<Napi::Object>())->patch;
    if (!combination.combine(other, left_to_right)) {
      throw Napi::TypeError::New(env, InvalidSpliceMessage);
    }
    left_to_right = !left_to_right;
  }

  return from_patch(env, std::move(combination));
}

Napi::Value PatchWrapper::get_dot_graph(const Napi::CallbackInfo &info) {
  return Napi::String::New(info.Env(), patch.get_dot_graph());
}

Napi::Value PatchWrapper::get_json(const Napi::CallbackInfo &info) {
  return Napi::String::New(info.Env(), patch.get_json());
}

Napi::Value PatchWrapper::get_change_count(const Napi::CallbackInfo &info) {
  uint32_t change_count = patch.get_change_count();
  return Napi::Number::New(info.Env(), change_count);
}

Napi::Value PatchWrapper::get_bounds(const Napi::CallbackInfo &info) {
  auto bounds = patch.get_bounds();
  if (bounds) return ChangeWrapper::FromChange(info.Env(), *bounds);
  return info.Env().Undefined();
}

void PatchWrapper::rebalance(const Napi::CallbackInfo &) {
  patch.rebalance();
}
