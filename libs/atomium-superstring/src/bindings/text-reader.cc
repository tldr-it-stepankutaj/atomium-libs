#include "text-slice.h"
#include "text-reader.h"
#include "addon-data.h"
#include "encoding-conversion.h"
#include "text-buffer-wrapper.h"

using std::move;
using std::string;

namespace {
struct ReaderArgs {
  TextBufferWrapper *text_buffer_wrapper;
  EncodingConversion conversion;
};

ReaderArgs parse_args(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  if (!info[0].IsObject()) {
    throw Napi::TypeError::New(env, "Cannot convert undefined or null to object");
  }
  TextBufferWrapper *text_buffer_wrapper = TextBufferWrapper::from_js(info[0]);

  string encoding_name = info[1].ToString().Utf8Value();
  auto conversion = transcoding_to(encoding_name.c_str());
  if (!conversion) {
    throw Napi::Error::New(env, string("Invalid encoding name: ") + encoding_name);
  }
  return ReaderArgs{text_buffer_wrapper, std::move(*conversion)};
}
}

void TextReader::init(Napi::Env env, Napi::Object exports) {
  Napi::Function constructor = DefineClass(env, "TextReader", {
    InstanceMethod<&TextReader::read>("read", napi_default_method),
    InstanceMethod<&TextReader::end>("end", napi_default_method),
    InstanceMethod<&TextReader::destroy>("destroy", napi_default_method),
  });
  exports.Set("TextReader", constructor);
}

TextReader::TextReader(const Napi::CallbackInfo &info) :
  Napi::ObjectWrap<TextReader>(info),
  snapshot{nullptr},
  slice_index{0},
  text_offset{0} {
  ReaderArgs args = parse_args(info);
  conversion.reset(new EncodingConversion(std::move(args.conversion)));
  owner = args.text_buffer_wrapper->state;
  snapshot = owner->text_buffer.create_snapshot();
  slices = snapshot->chunks();
  text_offset = slices[0].start_offset();
}

TextReader::~TextReader() {
  if (snapshot) delete snapshot;
}

Napi::Value TextReader::read(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  if (!is_uint8_array(info[0])) {
    throw Napi::Error::New(env, "Expected a buffer");
  }

  auto array = info[0].As<Napi::Uint8Array>();
  char *buffer = reinterpret_cast<char *>(array.Data());
  size_t buffer_length = array.ByteLength();
  size_t total_bytes_written = 0;

  for (;;) {
    if (slice_index == slices.size()) break;
    TextSlice &slice = slices[slice_index];
    size_t end_offset = slice.end_offset();
    size_t bytes_written = conversion->encode(
      slice.text->content,
      &text_offset,
      end_offset,
      buffer + total_bytes_written,
      buffer_length - total_bytes_written
    );
    if (bytes_written == 0) break;
    total_bytes_written += bytes_written;
    if (text_offset == end_offset) {
      slice_index++;
      if (slice_index == slices.size()) break;
      text_offset = slices[slice_index].start_offset();
    }
  }

  return Napi::Number::New(env, static_cast<double>(total_bytes_written));
}

void TextReader::end(const Napi::CallbackInfo &) {
  if (snapshot) {
    snapshot->flush_preceding_changes();
    delete snapshot;
    snapshot = nullptr;
  }
}

void TextReader::destroy(const Napi::CallbackInfo &) {
  if (snapshot) {
    delete snapshot;
    snapshot = nullptr;
  }
}
