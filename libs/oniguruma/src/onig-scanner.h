#ifndef SRC_ONIG_SCANNER_H_
#define SRC_ONIG_SCANNER_H_

#include <napi.h>

#include <memory>
#include <vector>

#include "onig-reg-exp.h"
#include "onig-result.h"
#include "onig-searcher.h"
#include "onig-string.h"

using ::std::shared_ptr;
using ::std::vector;

// Per-environment data (a process may load the addon in several worker threads / contexts).
struct OnigAddonData {
  Napi::FunctionReference onigStringCtor;
};

class OnigScanner : public Napi::ObjectWrap<OnigScanner> {
 public:
  static Napi::Function Init(Napi::Env env);
  explicit OnigScanner(const Napi::CallbackInfo& info);

  // { index, captureIndices: [{index, start, end, length}, ...] } or null
  static Napi::Value ResultToJs(Napi::Env env, OnigResult* result, const OnigString* source);

 private:
  Napi::Value FindNextMatch(const Napi::CallbackInfo& info);
  Napi::Value FindNextMatchSync(const Napi::CallbackInfo& info);

  vector<shared_ptr<OnigRegExp>> regExps;
  shared_ptr<OnigSearcher> searcher;
};

#endif  // SRC_ONIG_SCANNER_H_
