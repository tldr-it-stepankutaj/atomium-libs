#ifndef NODE_TREE_SITTER_CONVERSIONS_H_
#define NODE_TREE_SITTER_CONVERSIONS_H_

#include <napi.h>
#include <tree_sitter/api.h>

namespace node_tree_sitter {

void InitConversions(Napi::Env env, Napi::Object exports);
Napi::Object RangeToJS(Napi::Env, const TSRange &);
Napi::Object PointToJS(Napi::Env, const TSPoint &);
void TransferPoint(Napi::Env, const TSPoint &);
Napi::Number ByteCountToJS(Napi::Env, uint32_t);

// These throw a JS TypeError (C++ exception) on invalid input.
TSPoint PointFromJS(Napi::Value);
uint32_t ByteCountFromJS(Napi::Value);
TSRange RangeFromJS(Napi::Value);

}  // namespace node_tree_sitter

#endif  // NODE_TREE_SITTER_CONVERSIONS_H_
