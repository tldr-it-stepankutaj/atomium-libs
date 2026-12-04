#ifndef NODE_TREE_SITTER_ADDON_H_
#define NODE_TREE_SITTER_ADDON_H_

#include <napi.h>
#include <tree_sitter/api.h>

namespace node_tree_sitter {

// Per-environment state (replaces the file-level statics / Nan::Persistents of
// the nan version, so the addon can be loaded in several worker threads).
struct AddonData {
  Napi::ObjectReference exports;

  Napi::FunctionReference parser_constructor;
  Napi::FunctionReference tree_constructor;
  Napi::FunctionReference tree_cursor_constructor;
  Napi::FunctionReference query_constructor;

  // JS callback that maps a legacy (nan) grammar object to a language handle.
  Napi::FunctionReference language_resolver;

  // Shared buffers used to marshal nodes / points without allocating objects.
  // The ArrayBuffers are allocated by V8 (V8 sandbox: no external memory).
  Napi::Reference<Napi::ArrayBuffer> node_transfer_holder;
  uint32_t *node_transfer_buffer = nullptr;
  uint32_t node_transfer_length = 0;

  Napi::Reference<Napi::ArrayBuffer> point_transfer_holder;
  uint32_t *point_transfer_buffer = nullptr;

  TSQueryCursor *query_cursor = nullptr;
  TSTreeCursor scratch_cursor = {nullptr, nullptr, {0, 0}};

  ~AddonData() {
    if (query_cursor) ts_query_cursor_delete(query_cursor);
    ts_tree_cursor_delete(&scratch_cursor);
  }
};

inline AddonData *GetAddonData(Napi::Env env) {
  return env.GetInstanceData<AddonData>();
}

// Equivalent of the V8 ToUint32 conversion (wraps modulo 2^32, NaN/Infinity -> 0).
inline uint32_t ToUint32(Napi::Value value) {
  return value.ToNumber().Uint32Value();
}

// Equivalent of V8's Value::IsUint32.
inline bool IsUint32(Napi::Value value) {
  if (!value.IsNumber()) return false;
  double d = value.As<Napi::Number>().DoubleValue();
  return d >= 0 && d <= 4294967295.0 && d == static_cast<double>(static_cast<uint32_t>(d));
}

// Property attributes for class methods that JS wrappers re-assign.
static const napi_property_attributes kMethodAttributes =
    static_cast<napi_property_attributes>(napi_writable | napi_configurable);
static const napi_property_attributes kAccessorAttributes = napi_configurable;

}  // namespace node_tree_sitter

#endif  // NODE_TREE_SITTER_ADDON_H_
