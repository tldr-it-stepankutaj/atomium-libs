#ifndef NODE_TREE_SITTER_NODE_H_
#define NODE_TREE_SITTER_NODE_H_

#include <napi.h>
#include <cstring>
#include <tree_sitter/api.h>
#include "./tree.h"

namespace node_tree_sitter {
namespace node_methods {

void Init(Napi::Env, Napi::Object);

// Writes `node` into the shared transfer buffer and returns the node's symbol
// (a number), `null` for a null node, or the cached JS node object.
Napi::Value GetMarshalNode(Napi::Env, const Tree *, TSNode);
Napi::Value GetMarshalNodes(Napi::Env, const Tree *, const TSNode *, uint32_t node_count);
// Reads the node from the shared transfer buffer. Throws if `tree` is null.
TSNode UnmarshalNode(Napi::Env, const Tree *tree);

static inline const void *UnmarshalNodeId(const uint32_t *buffer) {
  const void *result;
  memcpy(&result, buffer, sizeof(result));
  return result;
}

static inline void MarshalNodeId(const void *id, uint32_t *buffer) {
  memset(buffer, 0, sizeof(uint64_t));
  memcpy(buffer, &id, sizeof(id));
}

}  // namespace node_methods
}  // namespace node_tree_sitter

#endif  // NODE_TREE_SITTER_NODE_H_
