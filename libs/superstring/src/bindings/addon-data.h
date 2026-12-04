#ifndef SUPERSTRING_ADDON_DATA_H
#define SUPERSTRING_ADDON_DATA_H

#include <napi.h>

// Per-environment state (one instance per Node.js context / worker thread).
// Holds the constructors that native code needs to instantiate JS objects.
struct AddonData {
  Napi::FunctionReference point_ctor;
  Napi::FunctionReference range_ctor;
  Napi::FunctionReference change_ctor;
  Napi::FunctionReference patch_ctor;
  Napi::FunctionReference marker_index_ctor;
  Napi::FunctionReference text_buffer_ctor;
  Napi::FunctionReference text_writer_ctor;
  Napi::FunctionReference subsequence_match_ctor;
  Napi::FunctionReference snapshot_ctor;
  Napi::FunctionReference set_ctor;     // global `Set`
  Napi::FunctionReference regexp_ctor;  // global `RegExp`
};

inline AddonData *addon_data(Napi::Env env) {
  return env.GetInstanceData<AddonData>();
}

// True for Uint8Array and Buffer (Buffer is a Uint8Array subclass).
inline bool is_uint8_array(Napi::Value value) {
  return value.IsTypedArray() &&
    value.As<Napi::TypedArray>().TypedArrayType() == napi_uint8_array;
}

// Reports an exception thrown by a user callback as an uncaught exception
// (what node::MakeCallback did for the old nan-based implementation).
inline void report_uncaught(Napi::Env env, const Napi::Error &error) {
  napi_fatal_exception(env, error.Value());
}

#endif // SUPERSTRING_ADDON_DATA_H
