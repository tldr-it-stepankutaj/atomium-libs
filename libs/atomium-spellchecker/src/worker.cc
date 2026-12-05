#include "worker.h"

#include <napi.h>
#include "spellchecker.h"

#include <memory>
#include <string>
#include <vector>
#include <utility>

Napi::Array MisspelledRangesToArray(Napi::Env env, const std::vector<MisspelledRange>& ranges) {
  Napi::Array result = Napi::Array::New(env);
  for (size_t index = 0; index < ranges.size(); ++index) {
    Napi::Object misspelled_range = Napi::Object::New(env);
    misspelled_range.Set("start", Napi::Number::New(env, static_cast<uint32_t>(ranges[index].start)));
    misspelled_range.Set("end", Napi::Number::New(env, static_cast<uint32_t>(ranges[index].end)));
    result.Set(static_cast<uint32_t>(index), misspelled_range);
  }
  return result;
}

CheckSpellingWorker::CheckSpellingWorker(
  std::vector<uint16_t>&& corpus,
  SpellcheckerImplementation* impl,
  Napi::Object owner,
  Napi::Function callback
) : Napi::AsyncWorker(callback), corpus(std::move(corpus)), impl(impl),
    owner(Napi::Persistent(owner))
{
  // No-op
}

CheckSpellingWorker::~CheckSpellingWorker()
{
  // No-op
}

void CheckSpellingWorker::Execute() {
  try {
    std::unique_ptr<SpellcheckerThreadView> view = impl->CreateThreadView();
    misspelled_ranges = view->CheckSpelling(corpus.data(), corpus.size());
  } catch (const std::exception& e) {
    SetError(e.what());
  }
}

void CheckSpellingWorker::OnOK() {
  Napi::Env env = Env();
  Napi::HandleScope scope(env);
  Callback().Call({env.Null(), MisspelledRangesToArray(env, misspelled_ranges)});
}
