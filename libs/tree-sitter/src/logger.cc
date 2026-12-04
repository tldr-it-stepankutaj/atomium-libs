#include "./logger.h"
#include <string>

namespace node_tree_sitter {

using std::string;

void Logger::Log(void *payload, TSLogType type, const char *message_str) {
  Logger *debugger = static_cast<Logger *>(payload);
  Napi::Env env = debugger->func.Env();
  Napi::HandleScope scope(env);
  Napi::Function fn = debugger->func.Value();

  try {
    string message(message_str);
    string param_sep = " ";
    size_t param_sep_pos = message.find(param_sep, 0);

    Napi::String type_name = Napi::String::New(env, (type == TSLogTypeParse) ? "parse" : "lex");
    Napi::String name = Napi::String::New(env, message.substr(0, param_sep_pos));
    Napi::Object params = Napi::Object::New(env);

    while (param_sep_pos != string::npos) {
      size_t key_pos = param_sep_pos + param_sep.size();
      size_t value_sep_pos = message.find(":", key_pos);

      if (value_sep_pos == string::npos)
        break;

      size_t val_pos = value_sep_pos + 1;
      param_sep = ", ";
      param_sep_pos = message.find(param_sep, value_sep_pos);

      string key = message.substr(key_pos, (value_sep_pos - key_pos));
      string value = message.substr(val_pos, (param_sep_pos - val_pos));
      params.Set(Napi::String::New(env, key), Napi::String::New(env, value));
    }

    try {
      fn.Call(env.Global(), {name, params, type_name});
    } catch (const Napi::Error &error) {
      Napi::Object console = env.Global().Get("console").As<Napi::Object>();
      Napi::Function error_fn = console.Get("error").As<Napi::Function>();
      error_fn.Call(console, {Napi::String::New(env, "Error in debug callback:"), error.Value()});
    }
  } catch (const Napi::Error &) {
    // Never let a C++ exception unwind through the tree-sitter C frames.
  }
}

TSLogger Logger::Make(Napi::Function func) {
  TSLogger result;
  Logger *logger = new Logger();
  logger->func = Napi::Persistent(func);
  result.payload = static_cast<void *>(logger);
  result.log = Log;
  return result;
}

}  // namespace node_tree_sitter
