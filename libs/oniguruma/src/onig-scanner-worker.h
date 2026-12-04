#ifndef SRC_ONIG_SCANNER_WORKER_H_
#define SRC_ONIG_SCANNER_WORKER_H_

#include <napi.h>

#include <memory>
#include <string>
#include <vector>

#include "onig-reg-exp.h"
#include "onig-searcher.h"
#include "onig-string.h"

using ::std::shared_ptr;
using ::std::vector;

// Searches on a thread-pool thread, then calls callback(null, match | null) on the JS thread.
class OnigScannerWorker : public Napi::AsyncWorker {
 public:
  OnigScannerWorker(Napi::Function callback,
                    vector<shared_ptr<OnigRegExp>> regExps,
                    Napi::String v8String,
                    int charOffset)
    : Napi::AsyncWorker(callback),
      source(new OnigString(v8String)),
      charOffset(charOffset),
      searcher(new OnigSearcher(regExps)) {}

  void Execute() override;
  void OnOK() override;

 private:
  std::unique_ptr<OnigString> source;
  int charOffset;
  shared_ptr<OnigSearcher> searcher;
  shared_ptr<OnigResult> bestResult;
};

#endif  // SRC_ONIG_SCANNER_WORKER_H_
