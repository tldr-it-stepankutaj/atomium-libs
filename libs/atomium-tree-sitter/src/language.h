#ifndef NODE_TREE_SITTER_LANGUAGE_H_
#define NODE_TREE_SITTER_LANGUAGE_H_

#include <napi.h>
#include <tree_sitter/api.h>

namespace node_tree_sitter {
namespace language_methods {

void Init(Napi::Env, Napi::Object);

// Accepts (see README "Grammars"):
//  1. a `napi_external` carrying the "tree-sitter"/"language" type tag,
//  2. an object whose `language` property is such an external (grammars built
//     with node-addon-api: `{name, language}`),
//  3. a legacy nan grammar object (V8 internal field), resolved through a
//     JS-registered resolver + dlsym of the grammar's own `tree_sitter_<name>`.
// Throws TypeError("Invalid language object") / RangeError (ABI version).
const TSLanguage *UnwrapLanguage(Napi::Value);

}  // namespace language_methods
}  // namespace node_tree_sitter

#endif  // NODE_TREE_SITTER_LANGUAGE_H_
