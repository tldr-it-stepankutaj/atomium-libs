#ifndef NODE_TREE_SITTER_TREE_H_
#define NODE_TREE_SITTER_TREE_H_

#include <napi.h>
#include <unordered_map>
#include <tree_sitter/api.h>

namespace node_tree_sitter {

class Tree : public Napi::ObjectWrap<Tree> {
 public:
  static void Init(Napi::Env env, Napi::Object exports);
  // Takes ownership of `tree`; returns null for a null tree.
  static Napi::Value NewInstance(Napi::Env, TSTree *);
  // Returns nullptr if `value` is not a Tree.
  static const Tree *UnwrapTree(Napi::Value);

  explicit Tree(const Napi::CallbackInfo &);
  ~Tree();

  // A JS node object held weakly. The entry is owned by the finalizer attached
  // to the JS object; `tree` is cleared when the tree dies first.
  struct NodeCacheEntry {
    Tree *tree;
    const void *key;
    napi_ref node;
  };

  TSTree *tree_;
  std::unordered_map<const void *, NodeCacheEntry *> cached_nodes_;

  // The live JS node for a cache entry, or an empty value if collected.
  Napi::Value CachedNode(Napi::Env, const void *id) const;

 private:
  Napi::Value Edit(const Napi::CallbackInfo &);
  Napi::Value RootNode(const Napi::CallbackInfo &);
  Napi::Value PrintDotGraph(const Napi::CallbackInfo &);
  Napi::Value GetEditedRange(const Napi::CallbackInfo &);
  Napi::Value GetChangedRanges(const Napi::CallbackInfo &);
  Napi::Value CacheNode(const Napi::CallbackInfo &);
  Napi::Value CacheNodes(const Napi::CallbackInfo &);
};

}  // namespace node_tree_sitter

#endif  // NODE_TREE_SITTER_TREE_H_
