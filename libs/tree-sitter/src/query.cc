#include "./query.h"
#include <string>
#include <vector>
#include "./addon.h"
#include "./conversions.h"
#include "./language.h"
#include "./node.h"
#include "./tree.h"

namespace node_tree_sitter {

using std::vector;

static const char *query_error_names[] = {
  "TSQueryErrorNone",
  "TSQueryErrorSyntax",
  "TSQueryErrorNodeType",
  "TSQueryErrorField",
  "TSQueryErrorCapture",
};

static const napi_type_tag QUERY_TYPE_TAG = {0x2b6d1f0a5c9e4873, 0xa4d83e17f6b2c590};

void Query::Init(Napi::Env env, Napi::Object exports) {
  AddonData *data = GetAddonData(env);
  data->query_cursor = ts_query_cursor_new();

  Napi::Function ctor = DefineClass(env, "Query", {
    InstanceMethod("_matches", &Query::Matches, kMethodAttributes),
    InstanceMethod("_captures", &Query::Captures, kMethodAttributes),
    InstanceMethod("_getPredicates", &Query::GetPredicates, kMethodAttributes),
  });
  data->query_constructor = Napi::Persistent(ctor);
  exports.Set("Query", ctor);
}

Query::Query(const Napi::CallbackInfo &info) : Napi::ObjectWrap<Query>(info), query_(nullptr) {
  Napi::Env env = info.Env();
  Napi::Object self = info.This().As<Napi::Object>();

  const TSLanguage *language = nullptr;
  try {
    language = language_methods::UnwrapLanguage(info[0]);
  } catch (const Napi::Error &) {
    // Like the nan version, the later "Missing language argument" error
    // replaces the one thrown by the language check.
  }
  if (language == nullptr) throw Napi::Error::New(env, "Missing language argument");

  std::string source;
  if (info[1].IsString()) {
    source = info[1].As<Napi::String>().Utf8Value();
  } else if (info[1].IsBuffer()) {
    Napi::Buffer<char> buffer = info[1].As<Napi::Buffer<char>>();
    source.assign(buffer.Data(), buffer.Length());
  } else {
    throw Napi::Error::New(env, "Missing source argument");
  }

  uint32_t error_offset = 0;
  TSQueryError error_type = TSQueryErrorNone;
  TSQuery *query = ts_query_new(language, source.data(), source.size(), &error_offset, &error_type);

  if (error_offset > 0 || !query) {
    std::string message = "Query error of type ";
    message += query_error_names[error_type];
    message += " at position ";
    message += std::to_string(error_offset);
    if (query) ts_query_delete(query);
    throw Napi::Error::New(env, message);
  }

  query_ = query;
  self.TypeTag(&QUERY_TYPE_TAG);

  Napi::Value init = self.Get("_init");
  if (!init.IsFunction()) throw Napi::TypeError::New(env, "Query._init is not a function");
  init.As<Napi::Function>().Call(self, {});
}

Query::~Query() {
  if (query_) ts_query_delete(query_);
}

static Query *UnwrapQuery(Napi::Value value) {
  if (!value.IsObject()) return nullptr;
  Napi::Object object = value.As<Napi::Object>();
  if (!object.CheckTypeTag(&QUERY_TYPE_TAG)) return nullptr;
  return Query::Unwrap(object);
}

Napi::Value Query::GetPredicates(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  TSQuery *ts_query = query_;

  auto pattern_len = ts_query_pattern_count(ts_query);

  Napi::Array js_predicates = Napi::Array::New(env);

  for (size_t pattern_index = 0; pattern_index < pattern_len; pattern_index++) {
    uint32_t predicates_len;
    const TSQueryPredicateStep *predicates = ts_query_predicates_for_pattern(
        ts_query, pattern_index, &predicates_len);

    Napi::Array js_pattern_predicates = Napi::Array::New(env);

    if (predicates_len > 0) {
      Napi::Array js_predicate = Napi::Array::New(env);

      uint32_t a_index = 0;
      uint32_t p_index = 0;
      for (size_t i = 0; i < predicates_len; i++) {
        const TSQueryPredicateStep predicate = predicates[i];
        uint32_t len;
        switch (predicate.type) {
          case TSQueryPredicateStepTypeCapture: {
            js_predicate.Set(p_index++, Napi::Number::New(env, TSQueryPredicateStepTypeCapture));
            const char *name = ts_query_capture_name_for_id(ts_query, predicate.value_id, &len);
            js_predicate.Set(p_index++, Napi::String::New(env, name, len));
            break;
          }
          case TSQueryPredicateStepTypeString: {
            js_predicate.Set(p_index++, Napi::Number::New(env, TSQueryPredicateStepTypeString));
            const char *value = ts_query_string_value_for_id(ts_query, predicate.value_id, &len);
            js_predicate.Set(p_index++, Napi::String::New(env, value, len));
            break;
          }
          case TSQueryPredicateStepTypeDone:
            js_pattern_predicates.Set(a_index++, js_predicate);
            js_predicate = Napi::Array::New(env);
            p_index = 0;
            break;
        }
      }
    }

    js_predicates.Set(static_cast<uint32_t>(pattern_index), js_pattern_predicates);
  }

  return js_predicates;
}

namespace {

struct QueryArguments {
  Query *query;
  const Tree *tree;
  TSPoint start_point;
  TSPoint end_point;
};

QueryArguments ReadQueryArguments(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  QueryArguments args;
  args.query = UnwrapQuery(info.This());
  args.tree = Tree::UnwrapTree(info[0]);
  uint32_t start_row    = ToUint32(info[1]);
  uint32_t start_column = ToUint32(info[2]) << 1;
  uint32_t end_row      = ToUint32(info[3]);
  uint32_t end_column   = ToUint32(info[4]) << 1;

  if (args.query == nullptr) throw Napi::Error::New(env, "Missing argument query");
  if (args.tree == nullptr) throw Napi::Error::New(env, "Missing argument tree");

  args.start_point = {start_row, start_column};
  args.end_point = {end_row, end_column};
  return args;
}

}  // namespace

Napi::Value Query::Matches(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  QueryArguments args = ReadQueryArguments(info);
  TSQueryCursor *cursor = GetAddonData(env)->query_cursor;

  TSQuery *ts_query = args.query->query_;
  TSNode rootNode = node_methods::UnmarshalNode(env, args.tree);
  ts_query_cursor_set_point_range(cursor, args.start_point, args.end_point);
  ts_query_cursor_exec(cursor, ts_query, rootNode);

  Napi::Array js_matches = Napi::Array::New(env);
  uint32_t index = 0;
  vector<TSNode> nodes;
  TSQueryMatch match;

  while (ts_query_cursor_next_match(cursor, &match)) {
    js_matches.Set(index++, Napi::Number::New(env, match.pattern_index));

    for (uint16_t i = 0; i < match.capture_count; i++) {
      const TSQueryCapture &capture = match.captures[i];

      uint32_t capture_name_len = 0;
      const char *capture_name = ts_query_capture_name_for_id(
          ts_query, capture.index, &capture_name_len);

      nodes.push_back(capture.node);
      js_matches.Set(index++, Napi::String::New(env, capture_name, capture_name_len));
    }
  }

  Napi::Value js_nodes = node_methods::GetMarshalNodes(env, args.tree, nodes.data(), nodes.size());

  Napi::Array result = Napi::Array::New(env, 2);
  result.Set(0u, js_matches);
  result.Set(1u, js_nodes);
  return result;
}

Napi::Value Query::Captures(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  QueryArguments args = ReadQueryArguments(info);
  TSQueryCursor *cursor = GetAddonData(env)->query_cursor;

  TSQuery *ts_query = args.query->query_;
  TSNode rootNode = node_methods::UnmarshalNode(env, args.tree);
  ts_query_cursor_set_point_range(cursor, args.start_point, args.end_point);
  ts_query_cursor_exec(cursor, ts_query, rootNode);

  Napi::Array js_matches = Napi::Array::New(env);
  uint32_t index = 0;
  vector<TSNode> nodes;
  TSQueryMatch match;
  uint32_t capture_index;

  while (ts_query_cursor_next_capture(cursor, &match, &capture_index)) {
    js_matches.Set(index++, Napi::Number::New(env, match.pattern_index));
    js_matches.Set(index++, Napi::Number::New(env, capture_index));

    for (uint16_t i = 0; i < match.capture_count; i++) {
      const TSQueryCapture &capture = match.captures[i];

      uint32_t capture_name_len = 0;
      const char *capture_name = ts_query_capture_name_for_id(
          ts_query, capture.index, &capture_name_len);

      nodes.push_back(capture.node);
      js_matches.Set(index++, Napi::String::New(env, capture_name, capture_name_len));
    }
  }

  Napi::Value js_nodes = node_methods::GetMarshalNodes(env, args.tree, nodes.data(), nodes.size());

  Napi::Array result = Napi::Array::New(env, 2);
  result.Set(0u, js_matches);
  result.Set(1u, js_nodes);
  return result;
}

}  // namespace node_tree_sitter
