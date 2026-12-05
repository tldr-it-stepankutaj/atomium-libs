#include "./tree.h"
#include <string>
#include "./addon.h"
#include "./node.h"
#include "./conversions.h"

namespace node_tree_sitter {

using node_methods::UnmarshalNodeId;

static const napi_type_tag TREE_TYPE_TAG = {0x7f3a1c2e9b4d5a60, 0x91e2c4b7a8d30f15};

void Tree::Init(Napi::Env env, Napi::Object exports) {
  Napi::Function ctor = DefineClass(env, "Tree", {
    InstanceMethod("edit", &Tree::Edit, kMethodAttributes),
    InstanceMethod("rootNode", &Tree::RootNode, kMethodAttributes),
    InstanceMethod("printDotGraph", &Tree::PrintDotGraph, kMethodAttributes),
    InstanceMethod("getChangedRanges", &Tree::GetChangedRanges, kMethodAttributes),
    InstanceMethod("getEditedRange", &Tree::GetEditedRange, kMethodAttributes),
    InstanceMethod("_cacheNode", &Tree::CacheNode, kMethodAttributes),
    InstanceMethod("_cacheNodes", &Tree::CacheNodes, kMethodAttributes),
  });
  GetAddonData(env)->tree_constructor = Napi::Persistent(ctor);
  exports.Set("Tree", ctor);
}

Tree::Tree(const Napi::CallbackInfo &info) : Napi::ObjectWrap<Tree>(info), tree_(nullptr) {
  if (info.Length() < 1 || !info[0].IsExternal()) {
    throw Napi::TypeError::New(info.Env(), "Illegal constructor");
  }
  tree_ = info[0].As<Napi::External<TSTree>>().Data();
  info.This().As<Napi::Object>().TypeTag(&TREE_TYPE_TAG);
}

Tree::~Tree() {
  if (tree_) ts_tree_delete(tree_);
  for (auto &entry : cached_nodes_) {
    entry.second->tree = nullptr;
  }
}

Napi::Value Tree::NewInstance(Napi::Env env, TSTree *tree) {
  if (!tree) return env.Null();
  Napi::Function ctor = GetAddonData(env)->tree_constructor.Value();
  return ctor.New({Napi::External<TSTree>::New(env, tree)});
}

const Tree *Tree::UnwrapTree(Napi::Value value) {
  if (!value.IsObject()) return nullptr;
  Napi::Object object = value.As<Napi::Object>();
  if (!object.CheckTypeTag(&TREE_TYPE_TAG)) return nullptr;
  return Tree::Unwrap(object);
}

Napi::Value Tree::CachedNode(Napi::Env env, const void *id) const {
  auto it = cached_nodes_.find(id);
  if (it == cached_nodes_.end()) return Napi::Value();
  napi_value result = nullptr;
  napi_get_reference_value(env, it->second->node, &result);
  if (!result) return Napi::Value();  // collected, finalizer not run yet
  return Napi::Value(env, result);
}

static uint32_t ReadNumber(Napi::Value value, const char *name) {
  try {
    return ToUint32(value);
  } catch (const Napi::Error &) {
    throw Napi::TypeError::New(value.Env(), std::string(name) + " must be an integer");
  }
}

Napi::Value Tree::Edit(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();

  TSInputEdit edit;
  edit.start_point.row = ReadNumber(info[0], "startPosition.row");
  edit.start_point.column = ReadNumber(info[1], "startPosition.column") * 2;
  edit.old_end_point.row = ReadNumber(info[2], "oldEndPosition.row");
  edit.old_end_point.column = ReadNumber(info[3], "oldEndPosition.column") * 2;
  edit.new_end_point.row = ReadNumber(info[4], "newEndPosition.row");
  edit.new_end_point.column = ReadNumber(info[5], "newEndPosition.column") * 2;
  edit.start_byte = ReadNumber(info[6], "startIndex") * 2;
  edit.old_end_byte = ReadNumber(info[7], "oldEndIndex") * 2;
  edit.new_end_byte = ReadNumber(info[8], "newEndIndex") * 2;

  ts_tree_edit(tree_, &edit);

  for (auto it = cached_nodes_.begin(); it != cached_nodes_.end();) {
    Napi::Value value = CachedNode(env, it->first);
    if (value.IsEmpty()) {
      // Collected: detach (the pending finalizer frees the entry).
      it->second->tree = nullptr;
      it = cached_nodes_.erase(it);
      continue;
    }
    Napi::Object js_node = value.As<Napi::Object>();
    TSNode node;
    node.id = it->first;
    node.tree = tree_;
    for (unsigned i = 0; i < 4; i++) {
      node.context[i] = ToUint32(js_node.Get(i + 2));
    }

    ts_node_edit(&node, &edit);

    for (unsigned i = 0; i < 4; i++) {
      js_node.Set(i + 2, Napi::Number::New(env, node.context[i]));
    }
    ++it;
  }

  return info.This();
}

Napi::Value Tree::RootNode(const Napi::CallbackInfo &info) {
  return node_methods::GetMarshalNode(info.Env(), this, ts_tree_root_node(tree_));
}

Napi::Value Tree::GetChangedRanges(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  const Tree *other_tree = UnwrapTree(info[0]);
  if (!other_tree) throw Napi::TypeError::New(env, "Argument must be a tree");

  uint32_t range_count;
  TSRange *ranges = ts_tree_get_changed_ranges(tree_, other_tree->tree_, &range_count);

  Napi::Array result = Napi::Array::New(env, range_count);
  for (size_t i = 0; i < range_count; i++) {
    result.Set(static_cast<uint32_t>(i), RangeToJS(env, ranges[i]));
  }
  free(ranges);
  return result;
}

Napi::Value Tree::GetEditedRange(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  TSNode root = ts_tree_root_node(tree_);
  if (!ts_node_has_changes(root)) return env.Undefined();
  TSRange result = {
    ts_node_start_point(root),
    ts_node_end_point(root),
    ts_node_start_byte(root),
    ts_node_end_byte(root),
  };

  TSTreeCursor cursor = ts_tree_cursor_new(root);

  while (true) {
    if (!ts_tree_cursor_goto_first_child(&cursor)) break;
    while (true) {
      TSNode node = ts_tree_cursor_current_node(&cursor);
      if (ts_node_has_changes(node)) {
        result.start_byte = ts_node_start_byte(node);
        result.start_point = ts_node_start_point(node);
        break;
      } else if (!ts_tree_cursor_goto_next_sibling(&cursor)) {
        break;
      }
    }
  }

  while (ts_tree_cursor_goto_parent(&cursor)) {}

  while (true) {
    if (!ts_tree_cursor_goto_first_child(&cursor)) break;
    while (true) {
      TSNode node = ts_tree_cursor_current_node(&cursor);
      if (ts_node_has_changes(node)) {
        result.end_byte = ts_node_end_byte(node);
        result.end_point = ts_node_end_point(node);
      }

      if (!ts_tree_cursor_goto_next_sibling(&cursor)) {
        break;
      }
    }
  }

  ts_tree_cursor_delete(&cursor);
  return RangeToJS(env, result);
}

Napi::Value Tree::PrintDotGraph(const Napi::CallbackInfo &info) {
  ts_tree_print_dot_graph(tree_, stderr);
  return info.This();
}

static void FinalizeNode(napi_env env, void *data, void *) {
  Tree::NodeCacheEntry *entry = static_cast<Tree::NodeCacheEntry *>(data);
  if (entry->node) napi_delete_reference(env, entry->node);
  if (entry->tree) {
    auto it = entry->tree->cached_nodes_.find(entry->key);
    // The key may have been re-cached by a newer node object.
    if (it != entry->tree->cached_nodes_.end() && it->second == entry) {
      entry->tree->cached_nodes_.erase(it);
    }
  }
  delete entry;
}

static void CacheNodeForTree(Tree *tree, Napi::Env env, Napi::Object js_node) {
  uint32_t key_parts[2] = {ToUint32(js_node.Get(0u)), ToUint32(js_node.Get(1u))};
  const void *key = UnmarshalNodeId(key_parts);

  auto existing = tree->cached_nodes_.find(key);
  if (existing != tree->cached_nodes_.end()) {
    existing->second->tree = nullptr;
    tree->cached_nodes_.erase(existing);
  }

  auto entry = new Tree::NodeCacheEntry{tree, key, nullptr};
  // Weak (refcount 0) reference + finalizer: the entry dies with the JS node.
  napi_status status = napi_add_finalizer(env, js_node, entry, FinalizeNode, nullptr, &entry->node);
  if (status != napi_ok) {
    delete entry;
    return;
  }
  tree->cached_nodes_[key] = entry;
}

Napi::Value Tree::CacheNode(const Napi::CallbackInfo &info) {
  if (!info[0].IsObject()) throw Napi::TypeError::New(info.Env(), "Argument must be a node");
  CacheNodeForTree(this, info.Env(), info[0].As<Napi::Object>());
  return info.Env().Undefined();
}

Napi::Value Tree::CacheNodes(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  if (!info[0].IsArray()) throw Napi::TypeError::New(env, "Argument must be an array");
  Napi::Array js_nodes = info[0].As<Napi::Array>();
  uint32_t length = js_nodes.Length();

  for (uint32_t i = 0; i < length; i++) {
    CacheNodeForTree(this, env, js_nodes.Get(i).As<Napi::Object>());
  }
  return env.Undefined();
}

}  // namespace node_tree_sitter
