#include "text-writer.h"
#include "addon-data.h"
#include "string-conversion.h"

using std::string;
using std::move;
using std::u16string;

static EncodingConversion conversion_from_js(const Napi::CallbackInfo &info) {
  string encoding_name = info[0].ToString().Utf8Value();
  auto conversion = transcoding_from(encoding_name.c_str());
  if (!conversion) {
    throw Napi::Error::New(info.Env(), string("Invalid encoding name: ") + encoding_name);
  }
  return std::move(*conversion);
}

void TextWriter::init(Napi::Env env, Napi::Object exports) {
  Napi::Function constructor = DefineClass(env, "TextWriter", {
    InstanceMethod<&TextWriter::write>("write", napi_default_method),
    InstanceMethod<&TextWriter::end>("end", napi_default_method),
  });
  addon_data(env)->text_writer_ctor = Napi::Persistent(constructor);
  exports.Set("TextWriter", constructor);
}

TextWriter *TextWriter::from_js(Napi::Value value) {
  Napi::Env env = value.Env();
  if (!value.IsObject() ||
      !value.As<Napi::Object>().InstanceOf(addon_data(env)->text_writer_ctor.Value())) {
    throw Napi::TypeError::New(env, "Expected a TextWriter");
  }
  return Unwrap(value.As<Napi::Object>());
}

TextWriter::TextWriter(const Napi::CallbackInfo &info) :
  Napi::ObjectWrap<TextWriter>(info),
  conversion{conversion_from_js(info)} {}

void TextWriter::write(const Napi::CallbackInfo &info) {
  // Only real strings are treated as text; a Buffer must go through the
  // encoding-aware branch below (coercing it to a string would decode it as UTF-8).
  if (info[0].IsString()) {
    Napi::String js_chunk = info[0].As<Napi::String>();
    napi_env env = info.Env();
    size_t length = 0;
    napi_get_value_string_utf16(env, js_chunk, nullptr, 0, &length);

    size_t size = content.size();
    // Reserve room for the null terminator napi always writes, then drop it.
    content.resize(size + length + 1);
    size_t copied = 0;
    napi_status status = napi_get_value_string_utf16(env, js_chunk, &content[size], length + 1, &copied);
    content.resize(size + (status == napi_ok ? copied : 0));
  } else if (is_uint8_array(info[0])) {
    auto array = info[0].As<Napi::Uint8Array>();
    const char *data = reinterpret_cast<const char *>(array.Data());
    size_t length = array.ByteLength();
    if (!leftover_bytes.empty()) {
      leftover_bytes.insert(leftover_bytes.end(), data, data + length);
      data = leftover_bytes.data();
      length = leftover_bytes.size();
    }
    size_t bytes_written = conversion.decode(content, data, length);
    if (bytes_written < length) {
      // `data` may point into leftover_bytes itself: assign through a copy.
      std::vector<char> remaining(data + bytes_written, data + length);
      leftover_bytes = std::move(remaining);
    } else {
      leftover_bytes.clear();
    }
  }
}

void TextWriter::end(const Napi::CallbackInfo &) {
  if (!leftover_bytes.empty()) {
    conversion.decode(
      content,
      leftover_bytes.data(),
      leftover_bytes.size(),
      true
    );
  }
}

u16string TextWriter::get_text() {
  return std::move(content);
}
