#ifndef OPTIONS_H
#define OPTIONS_H

#include <cstdint>
#include <napi.h>
#include <string>

// Each of these reads an optional property of `options`. `out` is left untouched if the property is undefined.
// Throws a Napi::Error with a descriptive message if the property has the wrong type.
void get_string_option(const Napi::Object &options, const char *key_name, std::string &out);

void get_bool_option(const Napi::Object &options, const char *key_name, bool &out);

void get_uint_option(const Napi::Object &options, const char *key_name, uint_fast32_t &out);

#endif
