#include "onig-string.h"

#include <atomic>

namespace {
std::atomic<int> idGenerator(0);
}

Napi::Function OnigStringWrap::Init(Napi::Env env) {
  return DefineClass(env, "OnigString", {});
}

OnigStringWrap::OnigStringWrap(const Napi::CallbackInfo& info) : Napi::ObjectWrap<OnigStringWrap>(info) {
  Napi::Env env = info.Env();
  if (info.Length() < 1 || !info[0].IsString()) {
    throw Napi::TypeError::New(env, "Argument must be a string");
  }
  string_.reset(new OnigString(info[0].As<Napi::String>()));
  info.This().As<Napi::Object>().Set("content", info[0]);
}

OnigString::OnigString(Napi::String value)
  : uniqueId_(++idGenerator), utf8Value_(value.Utf8Value()), utf8_length_(utf8Value_.size()),
    utf16_length_(0), utf16OffsetToUtf8(nullptr), utf8OffsetToUtf16(nullptr) {
  // String length in UTF-16 code units, without copying the string.
  size_t utf16Length = 0;
  napi_get_value_string_utf16(value.Env(), value, nullptr, 0, &utf16Length);
  hasMultiByteChars = (utf16Length != utf8_length_);

  if (hasMultiByteChars) {
    std::u16string utf16Value = value.Utf16Value();
    utf16_length_ = utf16Value.size();

    utf16OffsetToUtf8 = new int[utf16_length_ + 1];
    utf16OffsetToUtf8[utf16_length_] = utf8_length_;

    utf8OffsetToUtf16 = new int[utf8_length_ + 1];
    utf8OffsetToUtf16[utf8_length_] = utf16_length_;

    // http://stackoverflow.com/a/148766
    int i8 = 0;
    for (int i16 = 0, len = utf16_length_; i16 < len; i16++) {
      uint16_t in = utf16Value[i16];

      unsigned int codepoint = in;
      bool wasSurrogatePair = false;

      if (in >= 0xd800 && in <= 0xdbff) {
        // Hit a high surrogate, try to look for a matching low surrogate
        if (i16 + 1 < len) {
          uint16_t next = utf16Value[i16 + 1];
          if (next >= 0xdc00 && next <= 0xdfff) {
            // Found the matching low surrogate
            codepoint = (((in - 0xd800) << 10) + 0x10000) | (next - 0xdc00);
            wasSurrogatePair = true;
          }
        }
      }

      utf16OffsetToUtf8[i16] = i8;

      if (codepoint <= 0x7f) {
        utf8OffsetToUtf16[i8++] = i16;
      } else if (codepoint <= 0x7ff) {
        utf8OffsetToUtf16[i8++] = i16;
        utf8OffsetToUtf16[i8++] = i16;
      } else if (codepoint <= 0xffff) {
        utf8OffsetToUtf16[i8++] = i16;
        utf8OffsetToUtf16[i8++] = i16;
        utf8OffsetToUtf16[i8++] = i16;
      } else {
        utf8OffsetToUtf16[i8++] = i16;
        utf8OffsetToUtf16[i8++] = i16;
        utf8OffsetToUtf16[i8++] = i16;
        utf8OffsetToUtf16[i8++] = i16;
      }

      if (wasSurrogatePair) {
        utf16OffsetToUtf8[i16 + 1] = utf16OffsetToUtf8[i16];
        i16++;
      }
    }
  }
}

OnigString::~OnigString() {
  if (hasMultiByteChars) {
    delete []utf16OffsetToUtf8;
    delete []utf8OffsetToUtf16;
  }
}

int OnigString::ConvertUtf8OffsetToUtf16(int utf8Offset) const {
  if (hasMultiByteChars) {
    if (utf8Offset < 0) {
      return 0;
    }
    if ((size_t)utf8Offset > utf8_length_) {
      return utf16_length_;
    }
    return utf8OffsetToUtf16[utf8Offset];
  }
  return utf8Offset;
}

int OnigString::ConvertUtf16OffsetToUtf8(int utf16Offset) const {
  if (hasMultiByteChars) {
    if (utf16Offset < 0) {
      return 0;
    }
    if ((size_t)utf16Offset > utf16_length_) {
      return utf8_length_;
    }
    return utf16OffsetToUtf8[utf16Offset];
  }
  return utf16Offset;
}
