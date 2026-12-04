#include "./node.h"
#include <algorithm>
#include <string>
#include <vector>
#include "./addon.h"
#include "./conversions.h"
#include "./tree.h"
#include "./tree_cursor.h"

namespace node_tree_sitter {
namespace node_methods {

using std::vector;

static const uint32_t FIELD_COUNT_PER_NODE = 6;

static inline void setup_transfer_buffer(Napi::Env env, uint32_t node_count) {
  AddonData *data = GetAddonData(env);
  uint32_t new_length = node_count * FIELD_COUNT_PER_NODE;
  if (new_length > data->node_transfer_length) {
    // The ArrayBuffer is allocated by V8 (the V8 sandbox of Electron forbids
    // wrapping external memory). The persistent reference keeps it (and the
    // raw pointer) alive; JS re-reads `nodeTransferArray` on every call.
    data->node_transfer_length = new_length;
    auto buffer = Napi::ArrayBuffer::New(env, new_length * sizeof(uint32_t));
    data->node_transfer_holder = Napi::Persistent(buffer);
    data->node_transfer_buffer = static_cast<uint32_t *>(buffer.Data());
    data->exports.Value().Set("nodeTransferArray", Napi::Uint32Array::New(env, new_length, buffer, 0));
  }
}

static inline bool operator<=(const TSPoint &left, const TSPoint &right) {
  if (left.row < right.row) return true;
  if (left.row > right.row) return false;
  return left.column <= right.column;
}

static inline void write_node(uint32_t *p, TSNode node) {
  MarshalNodeId(node.id, p);
  p += 2;
  *(p++) = node.context[0];
  *(p++) = node.context[1];
  *(p++) = node.context[2];
  *(p++) = node.context[3];
}

Napi::Value GetMarshalNodes(Napi::Env env, const Tree *tree, const TSNode *nodes, uint32_t node_count) {
  Napi::Array result = Napi::Array::New(env, node_count);
  setup_transfer_buffer(env, node_count);
  uint32_t *p = GetAddonData(env)->node_transfer_buffer;
  for (unsigned i = 0; i < node_count; i++) {
    TSNode node = nodes[i];
    Napi::Value cached = tree->CachedNode(env, node.id);
    if (cached.IsEmpty()) {
      write_node(p, node);
      p += FIELD_COUNT_PER_NODE;
      if (node.id) {
        result.Set(i, Napi::Number::New(env, ts_node_symbol(node)));
      } else {
        result.Set(i, env.Null());
      }
    } else {
      result.Set(i, cached);
    }
  }
  return result;
}

Napi::Value GetMarshalNode(Napi::Env env, const Tree *tree, TSNode node) {
  Napi::Value cached = tree->CachedNode(env, node.id);
  if (cached.IsEmpty()) {
    setup_transfer_buffer(env, 1);
    write_node(GetAddonData(env)->node_transfer_buffer, node);
    if (node.id) {
      return Napi::Number::New(env, ts_node_symbol(node));
    }
  } else {
    return cached;
  }
  return env.Null();
}

static void MarshalNullNode(Napi::Env env) {
  memset(GetAddonData(env)->node_transfer_buffer, 0, FIELD_COUNT_PER_NODE * sizeof(uint32_t));
}

TSNode UnmarshalNode(Napi::Env env, const Tree *tree) {
  if (!tree || !tree->tree_) throw Napi::TypeError::New(env, "Argument must be a tree");

  const uint32_t *buffer = GetAddonData(env)->node_transfer_buffer;
  TSNode result = {{0, 0, 0, 0}, nullptr, nullptr};
  result.tree = tree->tree_;
  result.id = UnmarshalNodeId(&buffer[0]);
  result.context[0] = buffer[2];
  result.context[1] = buffer[3];
  result.context[2] = buffer[4];
  result.context[3] = buffer[5];
  return result;
}

// Common prologue: `info[0]` is the tree, the node is in the transfer buffer.
#define NODE_PROLOGUE                                      \
  Napi::Env env = info.Env();                              \
  const Tree *tree = Tree::UnwrapTree(info[0]);            \
  TSNode node = UnmarshalNode(env, tree);

#define NULL_NODE_RESULT \
  { MarshalNullNode(env); return env.Undefined(); }

static Napi::Value ToString(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) {
    char *string = ts_node_string(node);
    Napi::String result = Napi::String::New(env, string);
    free(string);
    return result;
  }
  return env.Undefined();
}

static Napi::Value IsMissing(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return Napi::Boolean::New(env, ts_node_is_missing(node));
  return env.Undefined();
}

static Napi::Value HasChanges(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return Napi::Boolean::New(env, ts_node_has_changes(node));
  return env.Undefined();
}

static Napi::Value HasError(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return Napi::Boolean::New(env, ts_node_has_error(node));
  return env.Undefined();
}

static Napi::Value FirstNamedChildForIndex(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) {
    uint32_t byte = ByteCountFromJS(info[1]);
    return GetMarshalNode(env, tree, ts_node_first_named_child_for_byte(node, byte));
  }
  NULL_NODE_RESULT
}

static Napi::Value FirstChildForIndex(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id && info.Length() > 1) {
    uint32_t byte = ByteCountFromJS(info[1]);
    return GetMarshalNode(env, tree, ts_node_first_child_for_byte(node, byte));
  }
  NULL_NODE_RESULT
}

static Napi::Value NamedDescendantForIndex(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) {
    uint32_t min = ByteCountFromJS(info[1]);
    uint32_t max = ByteCountFromJS(info[2]);
    return GetMarshalNode(env, tree, ts_node_named_descendant_for_byte_range(node, min, max));
  }
  NULL_NODE_RESULT
}

static Napi::Value DescendantForIndex(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) {
    uint32_t min = ByteCountFromJS(info[1]);
    uint32_t max = ByteCountFromJS(info[2]);
    return GetMarshalNode(env, tree, ts_node_descendant_for_byte_range(node, min, max));
  }
  NULL_NODE_RESULT
}

static Napi::Value NamedDescendantForPosition(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) {
    TSPoint min = PointFromJS(info[1]);
    TSPoint max = PointFromJS(info[2]);
    return GetMarshalNode(env, tree, ts_node_named_descendant_for_point_range(node, min, max));
  }
  NULL_NODE_RESULT
}

static Napi::Value DescendantForPosition(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) {
    TSPoint min = PointFromJS(info[1]);
    TSPoint max = PointFromJS(info[2]);
    return GetMarshalNode(env, tree, ts_node_descendant_for_point_range(node, min, max));
  }
  NULL_NODE_RESULT
}

static Napi::Value Type(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return Napi::String::New(env, ts_node_type(node));
  return env.Undefined();
}

static Napi::Value TypeId(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return Napi::Number::New(env, ts_node_symbol(node));
  return env.Undefined();
}

static Napi::Value IsNamed(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return Napi::Boolean::New(env, ts_node_is_named(node));
  return env.Undefined();
}

static Napi::Value StartIndex(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return Napi::Number::New(env, static_cast<int32_t>(ts_node_start_byte(node) / 2));
  return env.Undefined();
}

static Napi::Value EndIndex(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return Napi::Number::New(env, static_cast<int32_t>(ts_node_end_byte(node) / 2));
  return env.Undefined();
}

static Napi::Value StartPosition(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) TransferPoint(env, ts_node_start_point(node));
  return env.Undefined();
}

static Napi::Value EndPosition(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) TransferPoint(env, ts_node_end_point(node));
  return env.Undefined();
}

static Napi::Value Child(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) {
    if (!IsUint32(info[1])) throw Napi::TypeError::New(env, "Second argument must be an integer");
    return GetMarshalNode(env, tree, ts_node_child(node, ToUint32(info[1])));
  }
  NULL_NODE_RESULT
}

static Napi::Value NamedChild(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) {
    if (!IsUint32(info[1])) throw Napi::TypeError::New(env, "Second argument must be an integer");
    return GetMarshalNode(env, tree, ts_node_named_child(node, ToUint32(info[1])));
  }
  NULL_NODE_RESULT
}

static Napi::Value ChildCount(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return Napi::Number::New(env, ts_node_child_count(node));
  return env.Undefined();
}

static Napi::Value NamedChildCount(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return Napi::Number::New(env, ts_node_named_child_count(node));
  return env.Undefined();
}

static Napi::Value FirstChild(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return GetMarshalNode(env, tree, ts_node_child(node, 0));
  NULL_NODE_RESULT
}

static Napi::Value FirstNamedChild(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return GetMarshalNode(env, tree, ts_node_named_child(node, 0));
  NULL_NODE_RESULT
}

static Napi::Value LastChild(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) {
    uint32_t child_count = ts_node_child_count(node);
    if (child_count > 0) return GetMarshalNode(env, tree, ts_node_child(node, child_count - 1));
  }
  NULL_NODE_RESULT
}

static Napi::Value LastNamedChild(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) {
    uint32_t child_count = ts_node_named_child_count(node);
    if (child_count > 0) return GetMarshalNode(env, tree, ts_node_named_child(node, child_count - 1));
  }
  NULL_NODE_RESULT
}

static Napi::Value Parent(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return GetMarshalNode(env, tree, ts_node_parent(node));
  NULL_NODE_RESULT
}

static Napi::Value NextSibling(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return GetMarshalNode(env, tree, ts_node_next_sibling(node));
  NULL_NODE_RESULT
}

static Napi::Value NextNamedSibling(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return GetMarshalNode(env, tree, ts_node_next_named_sibling(node));
  NULL_NODE_RESULT
}

static Napi::Value PreviousSibling(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return GetMarshalNode(env, tree, ts_node_prev_sibling(node));
  NULL_NODE_RESULT
}

static Napi::Value PreviousNamedSibling(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) return GetMarshalNode(env, tree, ts_node_prev_named_sibling(node));
  NULL_NODE_RESULT
}

struct SymbolSet {
  vector<TSSymbol> symbols;
  void add(TSSymbol symbol) { symbols.push_back(symbol); }
  bool contains(TSSymbol symbol) const {
    return std::find(symbols.begin(), symbols.end(), symbol) != symbols.end();
  }
};

static SymbolSet symbol_set_from_js(Napi::Value value, const TSLanguage *language) {
  Napi::Env env = value.Env();
  const char *message = "Argument must be a string or array of strings";
  if (!value.IsArray()) throw Napi::TypeError::New(env, message);

  SymbolSet symbols;
  unsigned symbol_count = ts_language_symbol_count(language);

  Napi::Array js_types = value.As<Napi::Array>();
  for (unsigned i = 0, n = js_types.Length(); i < n; i++) {
    std::string node_type;
    try {
      node_type = js_types.Get(i).ToString().Utf8Value();
    } catch (const Napi::Error &) {
      throw Napi::TypeError::New(env, message);
    }

    if (node_type == "ERROR") {
      symbols.add(static_cast<TSSymbol>(-1));
    } else {
      for (TSSymbol j = 0; j < symbol_count; j++) {
        if (node_type == ts_language_symbol_name(language, j)) {
          symbols.add(j);
        }
      }
    }
  }

  return symbols;
}

static Napi::Value Children(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (!node.id) return env.Undefined();

  TSTreeCursor &cursor = GetAddonData(env)->scratch_cursor;
  vector<TSNode> result;
  ts_tree_cursor_reset(&cursor, node);
  if (ts_tree_cursor_goto_first_child(&cursor)) {
    do {
      result.push_back(ts_tree_cursor_current_node(&cursor));
    } while (ts_tree_cursor_goto_next_sibling(&cursor));
  }

  return GetMarshalNodes(env, tree, result.data(), result.size());
}

static Napi::Value NamedChildren(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (!node.id) return env.Undefined();

  TSTreeCursor &cursor = GetAddonData(env)->scratch_cursor;
  vector<TSNode> result;
  ts_tree_cursor_reset(&cursor, node);
  if (ts_tree_cursor_goto_first_child(&cursor)) {
    do {
      TSNode child = ts_tree_cursor_current_node(&cursor);
      if (ts_node_is_named(child)) result.push_back(child);
    } while (ts_tree_cursor_goto_next_sibling(&cursor));
  }

  return GetMarshalNodes(env, tree, result.data(), result.size());
}

static Napi::Value DescendantsOfType(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (!node.id) return env.Undefined();

  SymbolSet symbols = symbol_set_from_js(info[1], ts_tree_language(node.tree));

  TSPoint start_point = {0, 0};
  TSPoint end_point = {UINT32_MAX, UINT32_MAX};

  if (info.Length() > 2 && info[2].IsObject()) start_point = PointFromJS(info[2]);
  if (info.Length() > 3 && info[3].IsObject()) end_point = PointFromJS(info[3]);

  TSTreeCursor &cursor = GetAddonData(env)->scratch_cursor;
  vector<TSNode> found;
  ts_tree_cursor_reset(&cursor, node);
  auto already_visited_children = false;
  while (true) {
    TSNode descendant = ts_tree_cursor_current_node(&cursor);

    if (!already_visited_children) {
      if (ts_node_end_point(descendant) <= start_point) {
        if (ts_tree_cursor_goto_next_sibling(&cursor)) {
          already_visited_children = false;
        } else {
          if (!ts_tree_cursor_goto_parent(&cursor)) break;
          already_visited_children = true;
        }
        continue;
      }

      if (end_point <= ts_node_start_point(descendant)) break;

      if (symbols.contains(ts_node_symbol(descendant))) {
        found.push_back(descendant);
      }

      if (ts_tree_cursor_goto_first_child(&cursor)) {
        already_visited_children = false;
      } else if (ts_tree_cursor_goto_next_sibling(&cursor)) {
        already_visited_children = false;
      } else {
        if (!ts_tree_cursor_goto_parent(&cursor)) break;
        already_visited_children = true;
      }
    } else {
      if (ts_tree_cursor_goto_next_sibling(&cursor)) {
        already_visited_children = false;
      } else {
        if (!ts_tree_cursor_goto_parent(&cursor)) break;
      }
    }
  }

  return GetMarshalNodes(env, tree, found.data(), found.size());
}

static Napi::Value ChildNodesForFieldId(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (!node.id) return env.Undefined();

  uint32_t field_id;
  try {
    field_id = ToUint32(info[1]);
  } catch (const Napi::Error &) {
    throw Napi::TypeError::New(env, "Second argument must be an integer");
  }

  TSTreeCursor &cursor = GetAddonData(env)->scratch_cursor;
  vector<TSNode> result;
  ts_tree_cursor_reset(&cursor, node);
  if (ts_tree_cursor_goto_first_child(&cursor)) {
    do {
      TSNode child = ts_tree_cursor_current_node(&cursor);
      if (ts_tree_cursor_current_field_id(&cursor) == field_id) result.push_back(child);
    } while (ts_tree_cursor_goto_next_sibling(&cursor));
  }

  return GetMarshalNodes(env, tree, result.data(), result.size());
}

static Napi::Value ChildNodeForFieldId(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (node.id) {
    uint32_t field_id;
    try {
      field_id = ToUint32(info[1]);
    } catch (const Napi::Error &) {
      throw Napi::TypeError::New(env, "Second argument must be an integer");
    }
    return GetMarshalNode(env, tree, ts_node_child_by_field_id(node, field_id));
  }
  NULL_NODE_RESULT
}

static Napi::Value Closest(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  if (!node.id) return env.Undefined();

  SymbolSet symbols = symbol_set_from_js(info[1], ts_tree_language(node.tree));

  for (;;) {
    TSNode parent = ts_node_parent(node);
    if (!parent.id) break;
    if (symbols.contains(ts_node_symbol(parent))) {
      return GetMarshalNode(env, tree, parent);
    }
    node = parent;
  }

  NULL_NODE_RESULT
}

static Napi::Value Walk(const Napi::CallbackInfo &info) {
  NODE_PROLOGUE
  TSTreeCursor cursor = ts_tree_cursor_new(node);
  return TreeCursor::NewInstance(env, cursor);
}

void Init(Napi::Env env, Napi::Object exports) {
  struct MethodPair {
    const char *name;
    Napi::Value (*callback)(const Napi::CallbackInfo &);
  };

  MethodPair methods[] = {
    {"startIndex", StartIndex},
    {"endIndex", EndIndex},
    {"type", Type},
    {"typeId", TypeId},
    {"isNamed", IsNamed},
    {"parent", Parent},
    {"child", Child},
    {"namedChild", NamedChild},
    {"children", Children},
    {"namedChildren", NamedChildren},
    {"childCount", ChildCount},
    {"namedChildCount", NamedChildCount},
    {"firstChild", FirstChild},
    {"lastChild", LastChild},
    {"firstNamedChild", FirstNamedChild},
    {"lastNamedChild", LastNamedChild},
    {"nextSibling", NextSibling},
    {"nextNamedSibling", NextNamedSibling},
    {"previousSibling", PreviousSibling},
    {"previousNamedSibling", PreviousNamedSibling},
    {"startPosition", StartPosition},
    {"endPosition", EndPosition},
    {"isMissing", IsMissing},
    {"toString", ToString},
    {"firstChildForIndex", FirstChildForIndex},
    {"firstNamedChildForIndex", FirstNamedChildForIndex},
    {"descendantForIndex", DescendantForIndex},
    {"namedDescendantForIndex", NamedDescendantForIndex},
    {"descendantForPosition", DescendantForPosition},
    {"namedDescendantForPosition", NamedDescendantForPosition},
    {"hasChanges", HasChanges},
    {"hasError", HasError},
    {"descendantsOfType", DescendantsOfType},
    {"walk", Walk},
    {"closest", Closest},
    {"childNodeForFieldId", ChildNodeForFieldId},
    {"childNodesForFieldId", ChildNodesForFieldId},
  };

  Napi::Object result = Napi::Object::New(env);
  for (const MethodPair &method : methods) {
    result.Set(method.name, Napi::Function::New(env, method.callback, method.name));
  }

  setup_transfer_buffer(env, 1);
  exports.Set("NodeMethods", result);
}

}  // namespace node_methods
}  // namespace node_tree_sitter
