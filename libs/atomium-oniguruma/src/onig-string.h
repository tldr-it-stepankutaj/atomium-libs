#ifndef SRC_ONIG_STRING_H_
#define SRC_ONIG_STRING_H_

#include <napi.h>

#include <memory>
#include <string>

// A JS string captured as UTF-8 (what Oniguruma searches) plus, when the string has
// multi-byte characters, UTF-16 <-> UTF-8 offset tables. Plain C++ object: safe to use
// from worker threads once constructed (construction needs the JS thread).
class OnigString {
 public:
  explicit OnigString(Napi::String value);
  ~OnigString();

  int uniqueId() const { return uniqueId_; }

  const char* utf8_value() const { return utf8Value_.c_str(); }
  size_t utf8_length() const { return utf8_length_; }

  int ConvertUtf8OffsetToUtf16(int utf8Offset) const;
  int ConvertUtf16OffsetToUtf8(int utf16Offset) const;

 private:
  OnigString(const OnigString&);  // Disallow copying
  OnigString& operator=(const OnigString&);

  int uniqueId_;
  std::string utf8Value_;
  size_t utf8_length_;
  bool hasMultiByteChars;

  // - the following members are used only if hasMultiByteChars is true
  size_t utf16_length_;
  int* utf16OffsetToUtf8;
  int* utf8OffsetToUtf16;
};

// JS class `OnigString` (new OnigString(content); sets `.content`).
class OnigStringWrap : public Napi::ObjectWrap<OnigStringWrap> {
 public:
  static Napi::Function Init(Napi::Env env);
  explicit OnigStringWrap(const Napi::CallbackInfo& info);
  OnigString* string() { return string_.get(); }

 private:
  std::unique_ptr<OnigString> string_;
};

#endif  // SRC_ONIG_STRING_H_
