#ifndef WORKER_H
#define WORKER_H

#include <napi.h>

#include "spellchecker.h"

#include <vector>

using namespace spellchecker;

Napi::Array MisspelledRangesToArray(Napi::Env env, const std::vector<MisspelledRange>& ranges);

class CheckSpellingWorker : public Napi::AsyncWorker {
public:
  // `owner` keeps the Spellchecker JS object (which owns `impl`) alive until the work is done.
  CheckSpellingWorker(std::vector<uint16_t>&& corpus, SpellcheckerImplementation* impl,
                      Napi::Object owner, Napi::Function callback);
  ~CheckSpellingWorker();

  void Execute() override;
  void OnOK() override;
private:
  const std::vector<uint16_t> corpus;
  SpellcheckerImplementation* impl;
  Napi::ObjectReference owner;
  std::vector<MisspelledRange> misspelled_ranges;
};

#endif
