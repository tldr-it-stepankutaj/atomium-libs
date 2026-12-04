#ifndef NODE_TREE_SITTER_LOGGER_H_
#define NODE_TREE_SITTER_LOGGER_H_

#include <napi.h>
#include <tree_sitter/api.h>

namespace node_tree_sitter {

class Logger {
 public:
  static TSLogger Make(Napi::Function);
  static void Log(void *, TSLogType, const char *);

  Napi::FunctionReference func;
};

}  // namespace node_tree_sitter

#endif  // NODE_TREE_SITTER_LOGGER_H_
