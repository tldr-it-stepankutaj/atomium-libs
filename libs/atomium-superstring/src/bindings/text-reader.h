#ifndef SUPERSTRING_TEXT_READER_H
#define SUPERSTRING_TEXT_READER_H

#include <napi.h>
#include <memory>
#include "text.h"
#include "text-buffer.h"
#include "encoding-conversion.h"
#include "text-buffer-wrapper.h"

class TextReader : public Napi::ObjectWrap<TextReader> {
public:
  static void init(Napi::Env env, Napi::Object exports);

  explicit TextReader(const Napi::CallbackInfo &info);
  ~TextReader();

private:
  Napi::Value read(const Napi::CallbackInfo &info);
  void end(const Napi::CallbackInfo &info);
  void destroy(const Napi::CallbackInfo &info);

  // Keeps the TextBuffer alive for as long as the snapshot exists, independently
  // of garbage collection order. Declared first so it is released last.
  std::shared_ptr<TextBufferState> owner;
  TextBuffer::Snapshot *snapshot;
  std::vector<TextSlice> slices;
  size_t slice_index;
  size_t text_offset;
  std::unique_ptr<EncodingConversion> conversion;
};

#endif // SUPERSTRING_TEXT_READER_H
