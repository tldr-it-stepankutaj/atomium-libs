#ifndef SUPERSTRING_TEXT_WRITER_H
#define SUPERSTRING_TEXT_WRITER_H

#include <napi.h>
#include "text.h"
#include "encoding-conversion.h"

class TextWriter : public Napi::ObjectWrap<TextWriter> {
public:
  static void init(Napi::Env env, Napi::Object exports);
  // Throws a TypeError if the value is not a TextWriter.
  static TextWriter *from_js(Napi::Value);

  explicit TextWriter(const Napi::CallbackInfo &info);
  std::u16string get_text();

private:
  void write(const Napi::CallbackInfo &info);
  void end(const Napi::CallbackInfo &info);

  EncodingConversion conversion;
  std::vector<char> leftover_bytes;
  std::u16string content;
};

#endif // SUPERSTRING_TEXT_WRITER_H
