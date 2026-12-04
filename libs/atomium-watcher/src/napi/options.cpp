#include <cmath>
#include <cstdint>
#include <napi.h>
#include <sstream>
#include <string>

#include "options.h"

using std::ostringstream;
using std::string;

void get_string_option(const Napi::Object &options, const char *key_name, string &out)
{
  Napi::Value value = options.Get(key_name);
  if (value.IsUndefined()) return;

  if (!value.IsString()) {
    ostringstream message;
    message << "option " << key_name << " must be a String";
    throw Napi::Error::New(options.Env(), message.str());
  }

  out = value.As<Napi::String>().Utf8Value();
}

void get_bool_option(const Napi::Object &options, const char *key_name, bool &out)
{
  Napi::Value value = options.Get(key_name);
  if (value.IsUndefined()) return;

  if (!value.IsBoolean()) {
    ostringstream message;
    message << "configure() option " << key_name << " must be a Boolean";
    throw Napi::Error::New(options.Env(), message.str());
  }

  out = value.As<Napi::Boolean>().Value();
}

void get_uint_option(const Napi::Object &options, const char *key_name, uint_fast32_t &out)
{
  Napi::Value value = options.Get(key_name);
  if (value.IsUndefined()) return;

  bool valid = false;
  uint32_t as_uint = 0;
  if (value.IsNumber()) {
    double d = value.As<Napi::Number>().DoubleValue();
    if (d >= 0 && d <= 4294967295.0 && d == std::floor(d) && !(d == 0 && std::signbit(d))) {
      valid = true;
      as_uint = static_cast<uint32_t>(d);
    }
  }

  if (!valid) {
    ostringstream message;
    message << "configure() option " << key_name << " must be a non-negative integer";
    throw Napi::Error::New(options.Env(), message.str());
  }

  out = as_uint;
}
