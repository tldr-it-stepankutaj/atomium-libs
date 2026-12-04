#include "./parser.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "./addon.h"
#include "./conversions.h"
#include "./language.h"
#include "./logger.h"
#include "./tree.h"

namespace node_tree_sitter {

using std::pair;
using std::vector;

// Reads text from a JS callback `(offset, position) => string`.
class CallbackInput {
 public:
  CallbackInput(Napi::Env env, Napi::Function callback, Napi::Value js_buffer_size)
    : env(env),
      callback(callback),
      byte_offset(0),
      partial_string_offset(0) {
    uint32_t buffer_size = 0;
    try {
      buffer_size = ToUint32(js_buffer_size);
    } catch (const Napi::Error &) {}
    if (buffer_size == 0) buffer_size = 32 * 1024;
    buffer.resize(buffer_size);
  }

  TSInput Input() {
    TSInput result;
    result.payload = (void *)this;
    result.encoding = TSInputEncodingUTF16;
    result.read = Read;
    return result;
  }

 private:
  static const char *Read(void *payload, uint32_t byte, TSPoint position, uint32_t *bytes_read) {
    CallbackInput *reader = static_cast<CallbackInput *>(payload);
    *bytes_read = 0;

    // A C++ exception must never unwind through the tree-sitter C frames.
    try {
      Napi::HandleScope scope(reader->env);

      if (byte != reader->byte_offset) {
        reader->byte_offset = byte;
        reader->partial_string_offset = 0;
        reader->partial_string.clear();
      }

      if (!reader->partial_string_offset) {
        uint32_t utf16_unit = byte / 2;
        Napi::Value result_value;
        try {
          result_value = reader->callback.Call(reader->env.Global(), {
            Napi::Number::New(reader->env, utf16_unit),
            PointToJS(reader->env, position)
          });
        } catch (const Napi::Error &) {
          return nullptr;  // exceptions in the input callback end the input
        }
        if (!result_value.IsString()) return nullptr;

        // N-API cannot copy a substring, so copy the string once and serve
        // the following reads from the copy.
        Napi::String result = result_value.As<Napi::String>();
        size_t length = 0;
        napi_get_value_string_utf16(reader->env, result, nullptr, 0, &length);
        reader->partial_string.assign(length + 1, u'\0');
        napi_get_value_string_utf16(
          reader->env, result, &reader->partial_string[0], length + 1, &length
        );
        reader->partial_string.resize(length);
        reader->partial_string_offset = 0;
      }

      uint32_t start = reader->partial_string_offset;
      uint32_t remaining = static_cast<uint32_t>(reader->partial_string.size()) - start;
      uint32_t utf16_units_read = std::min<uint32_t>(remaining, static_cast<uint32_t>(reader->buffer.size()));
      std::copy_n(reader->partial_string.begin() + start, utf16_units_read, reader->buffer.begin());
      uint32_t end = start + utf16_units_read;
      *bytes_read = 2 * utf16_units_read;

      reader->byte_offset += *bytes_read;

      if (end < reader->partial_string.size()) {
        reader->partial_string_offset = end;
      } else {
        reader->partial_string_offset = 0;
        reader->partial_string.clear();
      }

      return reinterpret_cast<const char *>(reader->buffer.data());
    } catch (...) {
      *bytes_read = 0;
      return nullptr;
    }
  }

  Napi::Env env;
  Napi::Function callback;
  std::vector<uint16_t> buffer;
  size_t byte_offset;
  std::u16string partial_string;
  size_t partial_string_offset;
};

// Serves UTF-16 text that is already in native memory (one slice per chunk).
class TextBufferInput {
public:
  explicit TextBufferInput(std::u16string text)
    : text_(std::move(text)) {}

  TSInput input() {
    return TSInput{this, Read, TSInputEncodingUTF16};
  }

private:
  static const char *Read(void *payload, uint32_t byte, TSPoint position, uint32_t *length) {
    auto self = static_cast<TextBufferInput *>(payload);

    uint32_t goal_index = byte / 2;
    if (goal_index >= self->text_.size()) {
      *length = 0;
      return "";
    }

    // Hand out the whole remainder in one slice (like a single-chunk buffer).
    const char16_t *result = self->text_.data() + goal_index;
    *length = 2 * (static_cast<uint32_t>(self->text_.size()) - goal_index);
    return reinterpret_cast<const char *>(result);
  }

  std::u16string text_;
};

static std::u16string StringToUtf16(Napi::Value value) {
  Napi::String string = value.As<Napi::String>();
  size_t length = 0;
  napi_get_value_string_utf16(string.Env(), string, nullptr, 0, &length);
  std::u16string result(length + 1, u'\0');
  napi_get_value_string_utf16(string.Env(), string, &result[0], length + 1, &length);
  result.resize(length);
  return result;
}

void Parser::Init(Napi::Env env, Napi::Object exports) {
  Napi::Function ctor = DefineClass(env, "Parser", {
    InstanceMethod("getLogger", &Parser::GetLogger, kMethodAttributes),
    InstanceMethod("setLogger", &Parser::SetLogger, kMethodAttributes),
    InstanceMethod("setLanguage", &Parser::SetLanguage, kMethodAttributes),
    InstanceMethod("printDotGraphs", &Parser::PrintDotGraphs, kMethodAttributes),
    InstanceMethod("parse", &Parser::Parse, kMethodAttributes),
    InstanceMethod("parseTextBuffer", &Parser::ParseTextBuffer, kMethodAttributes),
    InstanceMethod("parseTextBufferSync", &Parser::ParseTextBufferSync, kMethodAttributes),
  });
  GetAddonData(env)->parser_constructor = Napi::Persistent(ctor);
  exports.Set("Parser", ctor);
  exports.Set("LANGUAGE_VERSION", Napi::Number::New(env, TREE_SITTER_LANGUAGE_VERSION));
}

Parser::Parser(const Napi::CallbackInfo &info)
  : Napi::ObjectWrap<Parser>(info), parser_(ts_parser_new()), is_parsing_async_(false) {}

Parser::~Parser() {
  TSLogger logger = ts_parser_logger(parser_);
  if (logger.payload && logger.log == Logger::Log) {
    delete static_cast<Logger *>(logger.payload);
  }
  ts_parser_delete(parser_);
}

static void handle_included_ranges(TSParser *parser, Napi::Value arg) {
  Napi::Env env = arg.Env();
  uint32_t last_included_range_end = 0;
  if (arg.IsArray()) {
    Napi::Array js_included_ranges = arg.As<Napi::Array>();
    vector<TSRange> included_ranges;
    for (unsigned i = 0; i < js_included_ranges.Length(); i++) {
      TSRange range = RangeFromJS(js_included_ranges.Get(i));
      if (range.start_byte < last_included_range_end) {
        throw Napi::RangeError::New(env, "Overlapping ranges");
      }
      last_included_range_end = range.end_byte;
      included_ranges.push_back(range);
    }
    ts_parser_set_included_ranges(parser, included_ranges.data(), included_ranges.size());
  } else {
    ts_parser_set_included_ranges(parser, nullptr, 0);
  }
}

static void check_not_in_use(Napi::Env env, const Parser *parser) {
  if (parser->is_parsing_async_) throw Napi::Error::New(env, "Parser is in use");
}

Napi::Value Parser::SetLanguage(const Napi::CallbackInfo &info) {
  check_not_in_use(info.Env(), this);
  const TSLanguage *language = language_methods::UnwrapLanguage(info[0]);
  ts_parser_set_language(parser_, language);
  return info.This();
}

Napi::Value Parser::Parse(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  check_not_in_use(env, this);

  if (!info[0].IsFunction()) throw Napi::TypeError::New(env, "Input must be a function");
  Napi::Function callback = info[0].As<Napi::Function>();

  const TSTree *old_tree = nullptr;
  if (info.Length() > 1 && !info[1].IsNull() && !info[1].IsUndefined()) {
    const Tree *tree = Tree::UnwrapTree(info[1]);
    if (!tree) throw Napi::TypeError::New(env, "Second argument must be a tree");
    old_tree = tree->tree_;
  }

  Napi::Value buffer_size = env.Null();
  if (info.Length() > 2) buffer_size = info[2];

  handle_included_ranges(parser_, info[3]);

  CallbackInput callback_input(env, callback, buffer_size);
  TSTree *tree = ts_parser_parse(parser_, old_tree, callback_input.Input());
  return Tree::NewInstance(env, tree);
}

class ParseWorker : public Napi::AsyncWorker {
  Parser *parser_;
  TSTree *new_tree_;
  std::unique_ptr<TextBufferInput> input_;

public:
  ParseWorker(Napi::Function callback, Napi::Object receiver, Parser *parser, std::unique_ptr<TextBufferInput> input) :
    Napi::AsyncWorker(receiver, callback, "tree-sitter.parseTextBuffer"),
    parser_(parser),
    new_tree_(nullptr),
    input_(std::move(input)) {}

  void Execute() override {
    TSLogger logger = ts_parser_logger(parser_->parser_);
    ts_parser_set_logger(parser_->parser_, TSLogger{0, 0});
    new_tree_ = ts_parser_parse(parser_->parser_, nullptr, input_->input());
    ts_parser_set_logger(parser_->parser_, logger);
  }

  void OnOK() override {
    parser_->is_parsing_async_ = false;
    input_.reset();
    Napi::Env env = Env();
    Callback().Call({Tree::NewInstance(env, new_tree_)});
  }

  void OnError(const Napi::Error &) override {
    parser_->is_parsing_async_ = false;
  }
};

Napi::Value Parser::ParseTextBuffer(const Napi::CallbackInfo &info) {
  // (callback, text, oldTree, includedRanges, syncTimeoutMicros)
  Napi::Env env = info.Env();
  check_not_in_use(env, this);

  const TSTree *old_tree = nullptr;
  if (info.Length() > 2 && info[2].IsObject()) {
    const Tree *tree = Tree::UnwrapTree(info[2]);
    if (!tree) throw Napi::TypeError::New(env, "Second argument must be a tree");
    old_tree = tree->tree_;
  }

  handle_included_ranges(parser_, info[3]);

  if (!info[0].IsFunction()) throw Napi::TypeError::New(env, "Callback must be a function");
  if (!info[1].IsString()) throw Napi::TypeError::New(env, "Text must be a string");
  Napi::Function callback = info[0].As<Napi::Function>();
  std::unique_ptr<TextBufferInput> input(new TextBufferInput(StringToUtf16(info[1])));

  // If a `syncTimeoutMicros` option is passed, parse synchronously
  // for the given amount of time before queuing an async task.
  double js_sync_timeout = -1;
  try {
    js_sync_timeout = info[4].ToNumber().DoubleValue();
  } catch (const Napi::Error &) {}
  if (js_sync_timeout > 0) {
    size_t sync_timeout;

    // If the timeout is `Infinity`, then parse synchronously with no timeout.
    if (!std::isfinite(js_sync_timeout)) {
      sync_timeout = 0;
    } else {
      try {
        sync_timeout = ToUint32(info[4]);
      } catch (const Napi::Error &) {
        throw Napi::TypeError::New(env, "The `syncTimeoutMicros` option must be a positive integer.");
      }
    }

    // Logging is disabled for this method, because we can't call the
    // logging callback from an async worker.
    TSLogger logger = ts_parser_logger(parser_);
    ts_parser_set_timeout_micros(parser_, sync_timeout);
    ts_parser_set_logger(parser_, TSLogger{0, 0});
    TSTree *result = ts_parser_parse(parser_, old_tree, input->input());
    ts_parser_set_timeout_micros(parser_, 0);
    ts_parser_set_logger(parser_, logger);

    if (result) {
      callback.Call(env.Global(), {Tree::NewInstance(env, result)});
      return env.Undefined();
    }
  }

  is_parsing_async_ = true;
  (new ParseWorker(callback, info.This().As<Napi::Object>(), this, std::move(input)))->Queue();
  return env.Undefined();
}

Napi::Value Parser::ParseTextBufferSync(const Napi::CallbackInfo &info) {
  // (text, oldTree, includedRanges)
  Napi::Env env = info.Env();
  check_not_in_use(env, this);

  const TSTree *old_tree = nullptr;
  if (info.Length() > 1 && info[1].IsObject()) {
    const Tree *tree = Tree::UnwrapTree(info[1]);
    if (!tree) throw Napi::TypeError::New(env, "Second argument must be a tree");
    old_tree = tree->tree_;
  }

  handle_included_ranges(parser_, info[2]);

  if (!info[0].IsString()) throw Napi::TypeError::New(env, "Text must be a string");
  TextBufferInput input(StringToUtf16(info[0]));
  TSTree *result = ts_parser_parse(parser_, old_tree, input.input());
  return Tree::NewInstance(env, result);
}

Napi::Value Parser::GetLogger(const Napi::CallbackInfo &info) {
  TSLogger current_logger = ts_parser_logger(parser_);
  if (current_logger.payload && current_logger.log == Logger::Log) {
    Logger *logger = static_cast<Logger *>(current_logger.payload);
    return logger->func.Value();
  }
  return info.Env().Null();
}

Napi::Value Parser::SetLogger(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  check_not_in_use(env, this);

  TSLogger current_logger = ts_parser_logger(parser_);

  if (info[0].IsFunction()) {
    if (current_logger.payload) delete static_cast<Logger *>(current_logger.payload);
    ts_parser_set_logger(parser_, Logger::Make(info[0].As<Napi::Function>()));
  } else if (!info[0].ToBoolean().Value()) {
    if (current_logger.payload) delete static_cast<Logger *>(current_logger.payload);
    ts_parser_set_logger(parser_, {0, 0});
  } else {
    throw Napi::TypeError::New(env, "Logger callback must either be a function or a falsy value");
  }

  return info.This();
}

Napi::Value Parser::PrintDotGraphs(const Napi::CallbackInfo &info) {
  check_not_in_use(info.Env(), this);
  if (info[0].ToBoolean().Value()) {
    ts_parser_print_dot_graphs(parser_, 2);
  } else {
    ts_parser_print_dot_graphs(parser_, -1);
  }
  return info.This();
}

}  // namespace node_tree_sitter
