#include "./tree_cursor.h"
#include "./addon.h"
#include "./conversions.h"
#include "./node.h"
#include "./tree.h"

namespace node_tree_sitter {

void TreeCursor::Init(Napi::Env env, Napi::Object exports) {
  Napi::Function ctor = DefineClass(env, "TreeCursor", {
    InstanceAccessor("startIndex", &TreeCursor::StartIndex, nullptr, kAccessorAttributes),
    InstanceAccessor("endIndex", &TreeCursor::EndIndex, nullptr, kAccessorAttributes),
    InstanceAccessor("nodeType", &TreeCursor::NodeType, nullptr, kAccessorAttributes),
    InstanceAccessor("nodeIsNamed", &TreeCursor::NodeIsNamed, nullptr, kAccessorAttributes),
    InstanceAccessor("currentFieldName", &TreeCursor::CurrentFieldName, nullptr, kAccessorAttributes),
    InstanceMethod("startPosition", &TreeCursor::StartPosition, kMethodAttributes),
    InstanceMethod("endPosition", &TreeCursor::EndPosition, kMethodAttributes),
    InstanceMethod("gotoParent", &TreeCursor::GotoParent, kMethodAttributes),
    InstanceMethod("gotoFirstChild", &TreeCursor::GotoFirstChild, kMethodAttributes),
    InstanceMethod("gotoFirstChildForIndex", &TreeCursor::GotoFirstChildForIndex, kMethodAttributes),
    InstanceMethod("gotoNextSibling", &TreeCursor::GotoNextSibling, kMethodAttributes),
    InstanceMethod("currentNode", &TreeCursor::CurrentNode, kMethodAttributes),
    InstanceMethod("reset", &TreeCursor::Reset, kMethodAttributes),
  });
  GetAddonData(env)->tree_cursor_constructor = Napi::Persistent(ctor);
  exports.Set("TreeCursor", ctor);
}

TreeCursor::TreeCursor(const Napi::CallbackInfo &info)
  : Napi::ObjectWrap<TreeCursor>(info), cursor_(), valid_(false) {
  if (info.Length() < 1 || !info[0].IsExternal()) {
    throw Napi::TypeError::New(info.Env(), "Illegal constructor");
  }
  TSTreeCursor *boxed = info[0].As<Napi::External<TSTreeCursor>>().Data();
  cursor_ = *boxed;
  delete boxed;
  valid_ = true;
}

TreeCursor::~TreeCursor() {
  if (valid_) ts_tree_cursor_delete(&cursor_);
}

Napi::Value TreeCursor::NewInstance(Napi::Env env, TSTreeCursor cursor) {
  Napi::Function ctor = GetAddonData(env)->tree_cursor_constructor.Value();
  return ctor.New({Napi::External<TSTreeCursor>::New(env, new TSTreeCursor(cursor))});
}

Napi::Value TreeCursor::GotoParent(const Napi::CallbackInfo &info) {
  return Napi::Boolean::New(info.Env(), ts_tree_cursor_goto_parent(&cursor_));
}

Napi::Value TreeCursor::GotoFirstChild(const Napi::CallbackInfo &info) {
  return Napi::Boolean::New(info.Env(), ts_tree_cursor_goto_first_child(&cursor_));
}

Napi::Value TreeCursor::GotoFirstChildForIndex(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  uint32_t index;
  try {
    index = ToUint32(info[0]);
  } catch (const Napi::Error &) {
    throw Napi::TypeError::New(env, "Argument must be an integer");
  }
  int64_t child_index = ts_tree_cursor_goto_first_child_for_byte(&cursor_, index * 2);
  if (child_index < 0) return env.Null();
  return Napi::Number::New(env, static_cast<uint32_t>(child_index));
}

Napi::Value TreeCursor::GotoNextSibling(const Napi::CallbackInfo &info) {
  return Napi::Boolean::New(info.Env(), ts_tree_cursor_goto_next_sibling(&cursor_));
}

Napi::Value TreeCursor::StartPosition(const Napi::CallbackInfo &info) {
  TSNode node = ts_tree_cursor_current_node(&cursor_);
  TransferPoint(info.Env(), ts_node_start_point(node));
  return info.Env().Undefined();
}

Napi::Value TreeCursor::EndPosition(const Napi::CallbackInfo &info) {
  TSNode node = ts_tree_cursor_current_node(&cursor_);
  TransferPoint(info.Env(), ts_node_end_point(node));
  return info.Env().Undefined();
}

Napi::Value TreeCursor::CurrentNode(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  const Tree *tree = Tree::UnwrapTree(info.This().As<Napi::Object>().Get("tree"));
  if (!tree) throw Napi::TypeError::New(env, "Argument must be a tree");
  TSNode node = ts_tree_cursor_current_node(&cursor_);
  return node_methods::GetMarshalNode(env, tree, node);
}

Napi::Value TreeCursor::Reset(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  const Tree *tree = Tree::UnwrapTree(info.This().As<Napi::Object>().Get("tree"));
  TSNode node = node_methods::UnmarshalNode(env, tree);
  ts_tree_cursor_reset(&cursor_, node);
  return env.Undefined();
}

Napi::Value TreeCursor::NodeType(const Napi::CallbackInfo &info) {
  TSNode node = ts_tree_cursor_current_node(&cursor_);
  return Napi::String::New(info.Env(), ts_node_type(node));
}

Napi::Value TreeCursor::NodeIsNamed(const Napi::CallbackInfo &info) {
  TSNode node = ts_tree_cursor_current_node(&cursor_);
  return Napi::Boolean::New(info.Env(), ts_node_is_named(node));
}

Napi::Value TreeCursor::CurrentFieldName(const Napi::CallbackInfo &info) {
  const char *field_name = ts_tree_cursor_current_field_name(&cursor_);
  if (field_name) return Napi::String::New(info.Env(), field_name);
  return info.Env().Undefined();
}

Napi::Value TreeCursor::StartIndex(const Napi::CallbackInfo &info) {
  TSNode node = ts_tree_cursor_current_node(&cursor_);
  return ByteCountToJS(info.Env(), ts_node_start_byte(node));
}

Napi::Value TreeCursor::EndIndex(const Napi::CallbackInfo &info) {
  TSNode node = ts_tree_cursor_current_node(&cursor_);
  return ByteCountToJS(info.Env(), ts_node_end_byte(node));
}

}  // namespace node_tree_sitter
