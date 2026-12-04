#include "onig-scanner-worker.h"

#include <exception>

#include "onig-scanner.h"

void OnigScannerWorker::Execute() {
  try {
    bestResult = searcher->Search(source.get(), charOffset);
  } catch (const std::exception& e) {
    SetError(e.what());
  }
}

void OnigScannerWorker::OnOK() {
  Napi::Env env = Env();
  Napi::HandleScope scope(env);
  Napi::Value result = bestResult != nullptr
    ? OnigScanner::ResultToJs(env, bestResult.get(), source.get())
    : env.Null();
  Callback().Call({env.Null(), result});
}
