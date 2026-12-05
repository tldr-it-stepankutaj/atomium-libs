#include "text-buffer-wrapper.h"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <sstream>
#include <iomanip>
#include <mutex>
#include <shared_mutex>
#include <stdio.h>
#include "addon-data.h"
#include "number-conversion.h"
#include "point-wrapper.h"
#include "range-wrapper.h"
#include "marker-index-wrapper.h"
#include "string-conversion.h"
#include "patch-wrapper.h"
#include "text-buffer-snapshot-wrapper.h"
#include "text-writer.h"
#include "text-slice.h"
#include "text-diff.h"
#include <sys/stat.h>

using std::move;
using std::pair;
using std::string;
using std::u16string;
using std::vector;
using std::wstring;
using number_conversion::uint32_from_js;

using SubsequenceMatch = TextBuffer::SubsequenceMatch;

#ifdef WIN32

#include <windows.h>
#include <io.h>

static wstring ToUTF16(string input) {
  wstring result;
  int length = MultiByteToWideChar(CP_UTF8, 0, input.c_str(), input.length(), NULL, 0);
  if (length > 0) {
    result.resize(length);
    MultiByteToWideChar(CP_UTF8, 0, input.c_str(), input.length(), &result[0], length);
  }
  return result;
}

static size_t get_file_size(FILE *file) {
  LARGE_INTEGER result;
  if (!GetFileSizeEx((HANDLE)_get_osfhandle(fileno(file)), &result)) {
    errno = GetLastError();
    return -1;
  }
  return static_cast<size_t>(result.QuadPart);
}

static FILE *open_file(const string &name, const char *flags) {
  wchar_t wide_flags[6] = {0, 0, 0, 0, 0, 0};
  size_t flag_count = strlen(flags);
  MultiByteToWideChar(CP_UTF8, 0, flags, flag_count, wide_flags, flag_count);
  return _wfopen(ToUTF16(name).c_str(), wide_flags);
}

#else

static size_t get_file_size(FILE *file) {
  struct stat file_stats;
  if (fstat(fileno(file), &file_stats) != 0) return -1;
  return file_stats.st_size;
}

static FILE *open_file(const std::string &name, const char *flags) {
  return fopen(name.c_str(), flags);
}

#endif

static size_t CHUNK_SIZE = 10 * 1024;

static const char *cached_regex_key = "__textBufferRegex";
static const napi_type_tag regex_type_tag = {0x5a8c3f1e7b2d4096ULL, 0x9d41c6e08f3b7a25ULL};
using SharedRegex = std::shared_ptr<Regex>;

static bool is_regexp(Napi::Env env, Napi::Value value) {
  if (!value.IsObject() || value.IsFunction()) return false;
  Napi::Object object = value.As<Napi::Object>();
  if (object.InstanceOf(addon_data(env)->regexp_ctor.Value())) return true;

  // A RegExp created in another realm (vm context, iframe) isn't an instance of
  // this realm's RegExp.
  Napi::Function to_string = env.Global().Get("Object").As<Napi::Object>()
    .Get("prototype").As<Napi::Object>().Get("toString").As<Napi::Function>();
  Napi::Value tag = to_string.Call(object, {});
  return tag.IsString() && tag.As<Napi::String>().Utf8Value() == "[object RegExp]";
}

// Compiles a pattern given as a string or RegExp. Compiled RegExps are cached
// on the RegExp object itself, so repeated searches don't recompile.
static SharedRegex regex_from_js(Napi::Value value) {
  Napi::Env env = value.Env();
  Napi::Object js_regex;
  u16string pattern;
  bool ignore_case = false;
  bool unicode = false;

  if (value.IsString()) {
    pattern = string_conversion::string_from_js(value);
  } else if (is_regexp(env, value)) {
    js_regex = value.As<Napi::Object>();
    Napi::Value stored = js_regex.Get(cached_regex_key);
    if (stored.IsExternal()) {
      auto external = stored.As<Napi::External<SharedRegex>>();
      if (external.CheckTypeTag(&regex_type_tag)) return *external.Data();
    }
    pattern = string_conversion::string_from_js(js_regex.Get("source"));
    Napi::Value flags = js_regex.Get("flags");
    string flag_string = flags.IsString() ? flags.As<Napi::String>().Utf8Value() : "";
    ignore_case = flag_string.find('i') != string::npos;
    unicode = flag_string.find('u') != string::npos;
  } else {
    throw Napi::TypeError::New(env, "Argument must be a RegExp");
  }

  u16string error_message;
  auto regex = std::make_shared<Regex>(pattern, &error_message, ignore_case, unicode);
  if (!error_message.empty()) {
    // new Error(message)
    Napi::Value js_error = env.Global().Get("Error").As<Napi::Function>().New({
      string_conversion::string_to_js(env, error_message)
    });
    throw Napi::Error(env, js_error);
  }

  if (!js_regex.IsEmpty()) {
    auto external = Napi::External<SharedRegex>::New(
      env,
      new SharedRegex(regex),
      [](Napi::Env, SharedRegex *regex) { delete regex; }
    );
    external.TypeTag(&regex_type_tag);
    try {
      js_regex.Set(cached_regex_key, external);
    } catch (const Napi::Error &) {
      // e.g. a frozen RegExp: just don't cache
    }
  }
  return regex;
}

// A subsequence match is an object of class `SubsequenceMatch` with own,
// enumerable `score`, `matchIndices` and `word` properties (the JS wrapper
// adds `positions`).
class SubsequenceMatchWrapper {
public:
  static void init(Napi::Env env) {
    addon_data(env)->subsequence_match_ctor = Napi::Persistent(
      Napi::Function::New(env, [](const Napi::CallbackInfo &) {}, "SubsequenceMatch")
    );
  }

  static Napi::Value from_subsequence_match(Napi::Env env, const SubsequenceMatch &match) {
    Napi::Object result = addon_data(env)->subsequence_match_ctor.New({});
    result.Set("score", Napi::Number::New(env, match.score));

    Napi::Array match_indices = Napi::Array::New(env, match.match_indices.size());
    for (size_t i = 0; i < match.match_indices.size(); i++) {
      match_indices.Set(static_cast<uint32_t>(i), Napi::Number::New(env, match.match_indices[i]));
    }
    result.Set("matchIndices", match_indices);

    result.Set("word", string_conversion::string_to_js(env, match.word));
    return result;
  }
};

void TextBufferWrapper::init(Napi::Env env, Napi::Object exports) {
  Napi::Function constructor = DefineClass(env, "TextBuffer", {
    InstanceMethod<&TextBufferWrapper::delete_>("delete", napi_default_method),
    InstanceMethod<&TextBufferWrapper::get_length>("getLength", napi_default_method),
    InstanceMethod<&TextBufferWrapper::get_extent>("getExtent", napi_default_method),
    InstanceMethod<&TextBufferWrapper::get_line_count>("getLineCount", napi_default_method),
    InstanceMethod<&TextBufferWrapper::has_astral>("hasAstral", napi_default_method),
    InstanceMethod<&TextBufferWrapper::get_character_at_position>("getCharacterAtPosition", napi_default_method),
    InstanceMethod<&TextBufferWrapper::get_text_in_range>("getTextInRange", napi_default_method),
    InstanceMethod<&TextBufferWrapper::set_text_in_range>("setTextInRange", napi_default_method),
    InstanceMethod<&TextBufferWrapper::get_text>("getText", napi_default_method),
    InstanceMethod<&TextBufferWrapper::set_text>("setText", napi_default_method),
    InstanceMethod<&TextBufferWrapper::line_for_row>("lineForRow", napi_default_method),
    InstanceMethod<&TextBufferWrapper::line_length_for_row>("lineLengthForRow", napi_default_method),
    InstanceMethod<&TextBufferWrapper::line_ending_for_row>("lineEndingForRow", napi_default_method),
    InstanceMethod<&TextBufferWrapper::get_lines>("getLines", napi_default_method),
    InstanceMethod<&TextBufferWrapper::character_index_for_position>("characterIndexForPosition", napi_default_method),
    InstanceMethod<&TextBufferWrapper::position_for_character_index>("positionForCharacterIndex", napi_default_method),
    InstanceMethod<&TextBufferWrapper::is_modified>("isModified", napi_default_method),
    InstanceMethod<&TextBufferWrapper::load>("load", napi_default_method),
    InstanceMethod<&TextBufferWrapper::base_text_matches_file>("baseTextMatchesFile", napi_default_method),
    InstanceMethod<&TextBufferWrapper::save>("save", napi_default_method),
    InstanceMethod<&TextBufferWrapper::load_sync>("loadSync", napi_default_method),
    InstanceMethod<&TextBufferWrapper::serialize_changes>("serializeChanges", napi_default_method),
    InstanceMethod<&TextBufferWrapper::deserialize_changes>("deserializeChanges", napi_default_method),
    InstanceMethod<&TextBufferWrapper::reset>("reset", napi_default_method),
    InstanceMethod<&TextBufferWrapper::base_text_digest>("baseTextDigest", napi_default_method),
    InstanceMethod<&TextBufferWrapper::find>("find", napi_default_method),
    InstanceMethod<&TextBufferWrapper::find_sync>("findSync", napi_default_method),
    InstanceMethod<&TextBufferWrapper::find_all>("findAll", napi_default_method),
    InstanceMethod<&TextBufferWrapper::find_all_sync>("findAllSync", napi_default_method),
    InstanceMethod<&TextBufferWrapper::find_and_mark_all_sync>("findAndMarkAllSync", napi_default_method),
    InstanceMethod<&TextBufferWrapper::find_words_with_subsequence_in_range>("findWordsWithSubsequenceInRange", napi_default_method),
    InstanceMethod<&TextBufferWrapper::dot_graph>("getDotGraph", napi_default_method),
    InstanceMethod<&TextBufferWrapper::get_snapshot>("getSnapshot", napi_default_method),
  });
  addon_data(env)->text_buffer_ctor = Napi::Persistent(constructor);
  SubsequenceMatchWrapper::init(env);
  exports.Set("TextBuffer", constructor);
}

TextBufferWrapper *TextBufferWrapper::from_js(Napi::Value value) {
  Napi::Env env = value.Env();
  if (!value.IsObject() ||
      !value.As<Napi::Object>().InstanceOf(addon_data(env)->text_buffer_ctor.Value())) {
    throw Napi::TypeError::New(env, "Expected a TextBuffer");
  }
  return Unwrap(value.As<Napi::Object>());
}

TextBufferWrapper::TextBufferWrapper(const Napi::CallbackInfo &info) :
  Napi::ObjectWrap<TextBufferWrapper>(info),
  state{std::make_shared<TextBufferState>()},
  text_buffer{state->text_buffer} {
  if (info.Length() > 0 && info[0].IsString()) {
    text_buffer.reset(string_conversion::string_from_js(info[0]));
  }
}

void TextBufferWrapper::delete_(const Napi::CallbackInfo &) {}

Napi::Value TextBufferWrapper::get_length(const Napi::CallbackInfo &info) {
  return Napi::Number::New(info.Env(), text_buffer.size());
}

Napi::Value TextBufferWrapper::get_extent(const Napi::CallbackInfo &info) {
  return PointWrapper::from_point(info.Env(), text_buffer.extent());
}

Napi::Value TextBufferWrapper::get_line_count(const Napi::CallbackInfo &info) {
  return Napi::Number::New(info.Env(), text_buffer.extent().row + 1);
}

Napi::Value TextBufferWrapper::has_astral(const Napi::CallbackInfo &info) {
  return Napi::Boolean::New(info.Env(), text_buffer.has_astral());
}

Napi::Value TextBufferWrapper::get_character_at_position(const Napi::CallbackInfo &info) {
  Point point = PointWrapper::point_from_js(info[0]);
  return string_conversion::char_to_js(info.Env(), text_buffer.character_at(point));
}

Napi::Value TextBufferWrapper::get_text_in_range(const Napi::CallbackInfo &info) {
  Range range = RangeWrapper::range_from_js(info[0]);
  return string_conversion::string_to_js(info.Env(), text_buffer.text_in_range(range));
}

Napi::Value TextBufferWrapper::get_text(const Napi::CallbackInfo &info) {
  return string_conversion::string_to_js(
    info.Env(),
    text_buffer.text(),
    "This buffer's content is too large to fit into a string.\n"
    "\n"
    "Consider using APIs like `getTextInRange` to access the data you need."
  );
}

void TextBufferWrapper::set_text_in_range(const Napi::CallbackInfo &info) {
  cancel_queued_workers();
  Range range = RangeWrapper::range_from_js(info[0]);
  u16string text = string_conversion::string_from_js(info[1]);
  text_buffer.set_text_in_range(range, std::move(text));
}

void TextBufferWrapper::set_text(const Napi::CallbackInfo &info) {
  cancel_queued_workers();
  u16string text = string_conversion::string_from_js(info[0]);
  text_buffer.set_text(std::move(text));
}

Napi::Value TextBufferWrapper::line_for_row(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  uint32_t row = uint32_from_js(info[0]);
  if (row > text_buffer.extent().row) return env.Undefined();

  napi_value result = nullptr;
  text_buffer.with_line_for_row(row, [env, &result](const char16_t *data, uint32_t size) {
    napi_create_string_utf16(env, data, size, &result);
  });
  if (!result) return env.Undefined();
  return Napi::Value(env, result);
}

Napi::Value TextBufferWrapper::line_length_for_row(const Napi::CallbackInfo &info) {
  auto result = text_buffer.line_length_for_row(uint32_from_js(info[0]));
  if (result) return Napi::Number::New(info.Env(), *result);
  return info.Env().Undefined();
}

Napi::Value TextBufferWrapper::line_ending_for_row(const Napi::CallbackInfo &info) {
  auto result = text_buffer.line_ending_for_row(uint32_from_js(info[0]));
  if (result) {
    return Napi::String::New(info.Env(), reinterpret_cast<const char16_t *>(result));
  }
  return info.Env().Undefined();
}

Napi::Value TextBufferWrapper::get_lines(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  uint32_t row_count = text_buffer.extent().row + 1;
  Napi::Array result = Napi::Array::New(env, row_count);

  for (uint32_t row = 0; row < row_count; row++) {
    auto text = text_buffer.text_in_range({{row, 0}, {row, UINT32_MAX}});
    result.Set(row, string_conversion::string_to_js(env, text));
  }

  return result;
}

Napi::Value TextBufferWrapper::character_index_for_position(const Napi::CallbackInfo &info) {
  Point position = PointWrapper::point_from_js(info[0]);
  return Napi::Number::New(info.Env(), text_buffer.clip_position(position).offset);
}

Napi::Value TextBufferWrapper::position_for_character_index(const Napi::CallbackInfo &info) {
  int64_t offset = number_conversion::int64_from_js(info[0]);
  return PointWrapper::from_point(
    info.Env(),
    text_buffer.position_for_offset(std::max<int64_t>(0, offset))
  );
}

static Napi::Value encode_ranges(Napi::Env env, const vector<Range> &ranges) {
  size_t length = ranges.size() * 4;
  Napi::ArrayBuffer buffer = Napi::ArrayBuffer::New(env, length * sizeof(uint32_t));
  if (length > 0) memcpy(buffer.Data(), ranges.data(), length * sizeof(uint32_t));
  return Napi::Uint32Array::New(env, length, buffer, 0);
}

static Napi::Function callback_from_js(Napi::Value value) {
  if (!value.IsFunction()) {
    throw Napi::TypeError::New(value.Env(), "Expected a callback function");
  }
  return value.As<Napi::Function>();
}

static Range search_range_from_js(Napi::Value value) {
  if (value.IsObject()) return RangeWrapper::range_from_js(value);
  return Range::all_inclusive();
}

template <bool single_result>
class TextBufferSearcher : public Napi::AsyncWorker {
  std::shared_ptr<TextBufferState> owner;  // outlives the snapshot
  std::unique_ptr<TextBuffer::Snapshot> snapshot;
  SharedRegex regex;
  Range search_range;
  vector<Range> matches;

public:
  TextBufferSearcher(Napi::Function completion_callback,
                     std::shared_ptr<TextBufferState> owner,
                     SharedRegex regex,
                     const Range &search_range) :
    AsyncWorker(completion_callback, "TextBuffer.find"),
    owner{owner},
    snapshot{owner->text_buffer.create_snapshot()},
    regex{regex},
    search_range(search_range) {}

  void Execute() override {
    if (single_result) {
      auto find_result = snapshot->find(*regex, search_range);
      if (find_result) {
        matches.push_back(*find_result);
      }
    } else {
      matches = snapshot->find_all(*regex, search_range);
    }
  }

  void OnOK() override {
    Napi::Env env = Env();
    snapshot.reset();
    Callback().Call(env.Global(), {env.Null(), encode_ranges(env, matches)});
  }
};

Napi::Value TextBufferWrapper::find_sync(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  SharedRegex regex = regex_from_js(info[0]);
  Range search_range = search_range_from_js(info[1]);

  auto match = text_buffer.find(*regex, search_range);
  vector<Range> matches;
  if (match) matches.push_back(*match);

  return encode_ranges(env, matches);
}

Napi::Value TextBufferWrapper::find_all_sync(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  SharedRegex regex = regex_from_js(info[0]);
  Range search_range = search_range_from_js(info[1]);

  return encode_ranges(env, text_buffer.find_all(*regex, search_range));
}

Napi::Value TextBufferWrapper::find_and_mark_all_sync(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  MarkerIndex *marker_index = MarkerIndexWrapper::from_js(info[0]);
  if (!marker_index) return env.Undefined();
  uint32_t next_id = uint32_from_js(info[1]);
  if (!info[2].IsBoolean()) return env.Undefined();
  bool exclusive = info[2].As<Napi::Boolean>().Value();

  SharedRegex regex = regex_from_js(info[3]);
  Range search_range = search_range_from_js(info[4]);

  unsigned count = text_buffer.find_and_mark_all(
    *marker_index,
    next_id,
    exclusive,
    *regex,
    search_range
  );

  return Napi::Number::New(env, count);
}

Napi::Value TextBufferWrapper::find(const Napi::CallbackInfo &info) {
  Napi::Function callback = callback_from_js(info[1]);
  SharedRegex regex = regex_from_js(info[0]);
  Range search_range = search_range_from_js(info[2]);
  (new TextBufferSearcher<true>(callback, state, regex, search_range))->Queue();
  return info.Env().Undefined();
}

Napi::Value TextBufferWrapper::find_all(const Napi::CallbackInfo &info) {
  Napi::Function callback = callback_from_js(info[1]);
  SharedRegex regex = regex_from_js(info[0]);
  Range search_range = search_range_from_js(info[2]);
  (new TextBufferSearcher<false>(callback, state, regex, search_range))->Queue();
  return info.Env().Undefined();
}

class FindWordsWithSubsequenceInRangeWorker : public Napi::AsyncWorker, public CancellableWorker {
  std::shared_ptr<TextBufferState> owner;
  std::unique_ptr<TextBuffer::Snapshot> snapshot;
  const u16string query;
  const u16string extra_word_characters;
  const size_t max_count;
  const Range range;
  vector<TextBuffer::SubsequenceMatch> result;
  std::shared_mutex snapshot_lock;

public:
  FindWordsWithSubsequenceInRangeWorker(Napi::Function completion_callback,
                                        std::shared_ptr<TextBufferState> owner,
                                        const u16string query,
                                        const u16string extra_word_characters,
                                        const size_t max_count,
                                        const Range range) :
    AsyncWorker(completion_callback, "TextBuffer.findWordsWithSubsequence"),
    owner{owner},
    snapshot{owner->text_buffer.create_snapshot()},
    query{query},
    extra_word_characters{extra_word_characters},
    max_count{max_count},
    range(range) {
    owner->outstanding_workers.insert(this);
  }

  ~FindWordsWithSubsequenceInRangeWorker() override {
    owner->outstanding_workers.erase(this);
  }

  void Execute() override {
    std::shared_lock<std::shared_mutex> lock(snapshot_lock);
    if (!snapshot) return;
    result = snapshot->find_words_with_subsequence_in_range(query, extra_word_characters, range);
  }

  void CancelIfQueued() override {
    std::unique_lock<std::shared_mutex> lock(snapshot_lock, std::try_to_lock);
    if (lock.owns_lock()) snapshot.reset();
  }

  void OnOK() override {
    Napi::Env env = Env();
    if (!snapshot) {
      Callback().Call(env.Global(), {env.Null()});
      return;
    }

    snapshot.reset();
    owner->outstanding_workers.erase(this);

    Napi::Array js_matches_array = Napi::Array::New(env);

    size_t positions_buffer_size = 0;
    for (const auto &subsequence_match : result) {
      positions_buffer_size += sizeof(uint32_t) + subsequence_match.positions.size() * sizeof(Point);
    }

    Napi::ArrayBuffer positions_buffer = Napi::ArrayBuffer::New(env, positions_buffer_size);
    uint32_t *positions_data = reinterpret_cast<uint32_t *>(positions_buffer.Data());

    uint32_t positions_array_index = 0;
    for (size_t i = 0; i < result.size() && i < max_count; i++) {
      const SubsequenceMatch &match = result[i];
      positions_data[positions_array_index++] = match.positions.size();
      uint32_t bytes_to_copy = match.positions.size() * sizeof(Point);
      if (bytes_to_copy > 0) {
        memcpy(
          positions_data + positions_array_index,
          match.positions.data(),
          bytes_to_copy
        );
      }
      positions_array_index += bytes_to_copy / sizeof(uint32_t);
      js_matches_array.Set(
        static_cast<uint32_t>(i),
        SubsequenceMatchWrapper::from_subsequence_match(env, match)
      );
    }

    auto positions_array = Napi::Uint32Array::New(
      env, positions_buffer_size / sizeof(uint32_t), positions_buffer, 0
    );
    Callback().Call(env.Global(), {js_matches_array, positions_array});
  }
};

Napi::Value TextBufferWrapper::find_words_with_subsequence_in_range(const Napi::CallbackInfo &info) {
  u16string query;
  u16string extra_word_characters;
  uint32_t max_count;
  Range range;
  try {
    query = string_conversion::string_from_js(info[0]);
    extra_word_characters = string_conversion::string_from_js(info[1]);
    max_count = uint32_from_js(info[2]);
    range = RangeWrapper::range_from_js(info[3]);
  } catch (const Napi::Error &) {
    throw Napi::Error::New(info.Env(), "Invalid arguments");
  }
  if (!info[4].IsFunction()) throw Napi::Error::New(info.Env(), "Invalid arguments");

  (new FindWordsWithSubsequenceInRangeWorker(
    info[4].As<Napi::Function>(),
    state,
    query,
    extra_word_characters,
    max_count,
    range
  ))->Queue();
  return info.Env().Undefined();
}

Napi::Value TextBufferWrapper::is_modified(const Napi::CallbackInfo &info) {
  return Napi::Boolean::New(info.Env(), text_buffer.is_modified());
}

static const int INVALID_ENCODING = -1;

struct Error {
  int number;
  const char *syscall;
};

// Mirrors node's errno -> name table for the errors file I/O can produce.
static const char *errno_name(int number) {
  switch (number) {
#define SUPERSTRING_ERRNO(name) case name: return #name;
#ifdef EPERM
    SUPERSTRING_ERRNO(EPERM)
#endif
#ifdef ENOENT
    SUPERSTRING_ERRNO(ENOENT)
#endif
#ifdef ESRCH
    SUPERSTRING_ERRNO(ESRCH)
#endif
#ifdef EINTR
    SUPERSTRING_ERRNO(EINTR)
#endif
#ifdef EIO
    SUPERSTRING_ERRNO(EIO)
#endif
#ifdef ENXIO
    SUPERSTRING_ERRNO(ENXIO)
#endif
#ifdef E2BIG
    SUPERSTRING_ERRNO(E2BIG)
#endif
#ifdef ENOEXEC
    SUPERSTRING_ERRNO(ENOEXEC)
#endif
#ifdef EBADF
    SUPERSTRING_ERRNO(EBADF)
#endif
#ifdef ECHILD
    SUPERSTRING_ERRNO(ECHILD)
#endif
#ifdef EAGAIN
    SUPERSTRING_ERRNO(EAGAIN)
#endif
#ifdef ENOMEM
    SUPERSTRING_ERRNO(ENOMEM)
#endif
#ifdef EACCES
    SUPERSTRING_ERRNO(EACCES)
#endif
#ifdef EFAULT
    SUPERSTRING_ERRNO(EFAULT)
#endif
#ifdef EBUSY
    SUPERSTRING_ERRNO(EBUSY)
#endif
#ifdef EEXIST
    SUPERSTRING_ERRNO(EEXIST)
#endif
#ifdef EXDEV
    SUPERSTRING_ERRNO(EXDEV)
#endif
#ifdef ENODEV
    SUPERSTRING_ERRNO(ENODEV)
#endif
#ifdef ENOTDIR
    SUPERSTRING_ERRNO(ENOTDIR)
#endif
#ifdef EISDIR
    SUPERSTRING_ERRNO(EISDIR)
#endif
#ifdef EINVAL
    SUPERSTRING_ERRNO(EINVAL)
#endif
#ifdef ENFILE
    SUPERSTRING_ERRNO(ENFILE)
#endif
#ifdef EMFILE
    SUPERSTRING_ERRNO(EMFILE)
#endif
#ifdef ENOTTY
    SUPERSTRING_ERRNO(ENOTTY)
#endif
#ifdef ETXTBSY
    SUPERSTRING_ERRNO(ETXTBSY)
#endif
#ifdef EFBIG
    SUPERSTRING_ERRNO(EFBIG)
#endif
#ifdef ENOSPC
    SUPERSTRING_ERRNO(ENOSPC)
#endif
#ifdef ESPIPE
    SUPERSTRING_ERRNO(ESPIPE)
#endif
#ifdef EROFS
    SUPERSTRING_ERRNO(EROFS)
#endif
#ifdef EMLINK
    SUPERSTRING_ERRNO(EMLINK)
#endif
#ifdef EPIPE
    SUPERSTRING_ERRNO(EPIPE)
#endif
#ifdef EDOM
    SUPERSTRING_ERRNO(EDOM)
#endif
#ifdef ERANGE
    SUPERSTRING_ERRNO(ERANGE)
#endif
#ifdef ENAMETOOLONG
    SUPERSTRING_ERRNO(ENAMETOOLONG)
#endif
#ifdef ENOLCK
    SUPERSTRING_ERRNO(ENOLCK)
#endif
#ifdef ENOSYS
    SUPERSTRING_ERRNO(ENOSYS)
#endif
#ifdef ENOTEMPTY
    SUPERSTRING_ERRNO(ENOTEMPTY)
#endif
#ifdef ELOOP
    SUPERSTRING_ERRNO(ELOOP)
#endif
#ifdef EILSEQ
    SUPERSTRING_ERRNO(EILSEQ)
#endif
#ifdef EOVERFLOW
    SUPERSTRING_ERRNO(EOVERFLOW)
#endif
#ifdef ECANCELED
    SUPERSTRING_ERRNO(ECANCELED)
#endif
#ifdef ENOTSUP
    SUPERSTRING_ERRNO(ENOTSUP)
#endif
#ifdef ESTALE
    SUPERSTRING_ERRNO(ESTALE)
#endif
#ifdef EDQUOT
    SUPERSTRING_ERRNO(EDQUOT)
#endif
#undef SUPERSTRING_ERRNO
    default: return "UNKNOWN";
  }
}

// Same shape as the exceptions created by node::ErrnoException:
// message "CODE, syscall 'path'" plus errno/code/path/syscall properties.
static Napi::Value error_to_js(Napi::Env env, Error error, const string &encoding_name, const string &file_name) {
  if (error.number == INVALID_ENCODING) {
    return Napi::Error::New(env, "Invalid encoding name: " + encoding_name).Value();
  }

  const char *code = errno_name(error.number);
  string message = string(code) + ", " + error.syscall + " '" + file_name + "'";
  Napi::Object result = Napi::Error::New(env, message).Value();
  result.Set("errno", Napi::Number::New(env, error.number));
  result.Set("code", Napi::String::New(env, code));
  result.Set("path", Napi::String::New(env, file_name));
  result.Set("syscall", Napi::String::New(env, error.syscall));
  return result;
}

template <typename Callback>
static u16string load_file(
  const string &file_name,
  const string &encoding_name,
  optional<Error> *error,
  const Callback &callback
) {
  auto conversion = transcoding_from(encoding_name.c_str());
  if (!conversion) {
    *error = Error{INVALID_ENCODING, nullptr};
    return u"";
  }

  FILE *file = open_file(file_name, "rb");
  if (!file) {
    *error = Error{errno, "open"};
    return u"";
  }

  size_t file_size = get_file_size(file);
  if (file_size == static_cast<size_t>(-1)) {
    *error = Error{errno, "stat"};
    fclose(file);
    return u"";
  }

  u16string loaded_string;
  vector<char> input_buffer(CHUNK_SIZE);
  loaded_string.reserve(file_size);
  if (!conversion->decode(
    loaded_string,
    file,
    input_buffer,
    [&callback, file_size](size_t bytes_read) {
      size_t percent_done = file_size > 0 ? 100 * bytes_read / file_size : 100;
      callback(percent_done);
    }
  )) {
    *error = Error{errno, "read"};
  }

  fclose(file);
  return loaded_string;
}

class Loader {
  std::shared_ptr<TextBufferState> owner;  // keeps `buffer` and the snapshot valid
  Napi::FunctionReference progress_callback;
  TextBuffer::Snapshot *snapshot;
  string file_name;
  string encoding_name;
  optional<Text> loaded_text;
  optional<Error> error;
  Patch patch;
  bool force;
  bool compute_patch;
  bool synchronous;
  bool progress_failed;
  std::unique_ptr<Napi::Error> progress_error;

 public:
  bool cancelled;

  struct Result {
    Napi::Value error;
    Napi::Value value;
  };

  Loader(std::shared_ptr<TextBufferState> owner, Napi::Function progress_callback,
         TextBuffer::Snapshot *snapshot, string &&file_name,
         string &&encoding_name, bool force, bool compute_patch, bool synchronous) :
    owner{owner},
    snapshot{snapshot},
    file_name{std::move(file_name)},
    encoding_name{std::move(encoding_name)},
    force{force},
    compute_patch{compute_patch},
    synchronous{synchronous},
    progress_failed{false},
    cancelled{false} {
    if (!progress_callback.IsEmpty()) this->progress_callback = Napi::Persistent(progress_callback);
  }

  Loader(std::shared_ptr<TextBufferState> owner, Napi::Function progress_callback,
         TextBuffer::Snapshot *snapshot, Text &&text,
         bool force, bool compute_patch) :
    owner{owner},
    snapshot{snapshot},
    loaded_text{std::move(text)},
    force{force},
    compute_patch{compute_patch},
    synchronous{false},
    progress_failed{false},
    cancelled{false} {
    if (!progress_callback.IsEmpty()) this->progress_callback = Napi::Persistent(progress_callback);
  }

  ~Loader() {
    delete snapshot;
  }

  bool has_progress_callback() const { return !progress_callback.IsEmpty(); }

  template <typename Callback>
  void Execute(const Callback &callback) {
    if (!loaded_text) loaded_text = Text{load_file(file_name, encoding_name, &error, callback)};
    if (!error && compute_patch) patch = text_diff(snapshot->base_text(), *loaded_text);
  }

  // Calls the progress callback. Exceptions it throws are reported as uncaught
  // exceptions (asynchronous loads), or rethrown once loading ends (synchronous loads).
  Napi::Value CallProgress(Napi::Env env, std::initializer_list<napi_value> args) {
    if (progress_failed) return env.Undefined();
    try {
      return progress_callback.Call(env.Global(), args);
    } catch (const Napi::Error &e) {
      if (synchronous) {
        progress_failed = true;
        progress_error.reset(new Napi::Error(e));
      } else {
        report_uncaught(env, e);
      }
      return Napi::Value();
    }
  }

  void RethrowProgressError() {
    if (progress_error) {
      std::unique_ptr<Napi::Error> error = std::move(progress_error);
      throw *error;
    }
  }

  Result Finish(Napi::Env env) {
    if (error) {
      delete snapshot;
      snapshot = nullptr;
      return {error_to_js(env, *error, encoding_name, file_name), env.Undefined()};
    }

    if (cancelled || (!force && owner->text_buffer.is_modified())) {
      delete snapshot;
      snapshot = nullptr;
      return {env.Null(), env.Null()};
    }

    TextBuffer *buffer = &owner->text_buffer;
    Patch inverted_changes = buffer->get_inverted_changes(snapshot);
    delete snapshot;
    snapshot = nullptr;

    if (compute_patch && inverted_changes.get_change_count() > 0) {
      inverted_changes.combine(patch);
      patch = std::move(inverted_changes);
    }

    bool has_changed;
    Napi::Value patch_wrapper;
    if (compute_patch) {
      has_changed = !compute_patch || patch.get_change_count() > 0;
      patch_wrapper = PatchWrapper::from_patch(env, std::move(patch));
    } else {
      has_changed = true;
      patch_wrapper = env.Null();
    }

    if (has_progress_callback()) {
      Napi::Value progress_result = CallProgress(env, {Napi::Number::New(env, 100), patch_wrapper});
      if (!progress_result.IsEmpty() && progress_result.IsBoolean() &&
          !progress_result.As<Napi::Boolean>().Value()) {
        return {env.Null(), env.Null()};
      }
    }

    if (has_changed) {
      buffer->reset(std::move(*loaded_text));
    } else {
      buffer->flush_changes();
    }

    return {env.Null(), patch_wrapper};
  }

  void CallProgressCallback(Napi::Env env, size_t percent_done) {
    if (!cancelled && has_progress_callback()) {
      Napi::Value progress_result = CallProgress(
        env, {Napi::Number::New(env, static_cast<uint32_t>(percent_done))}
      );
      if (!progress_result.IsEmpty() && progress_result.IsBoolean() &&
          !progress_result.As<Napi::Boolean>().Value()) {
        cancelled = true;
      }
    }
  }
};

// Loads in the thread pool. Progress notifications and the final completion
// are delivered through one thread-safe function so they reach JS in order.
class LoadWorker : public Napi::AsyncWorker {
  Loader loader;
  Napi::ThreadSafeFunction tsfn;
  bool has_progress;
  int last_percent;

  struct ProgressItem {
    LoadWorker *worker;
    size_t percent;
  };

  void Complete(Napi::Env env) {
    Loader::Result results = loader.Finish(env);
    Callback().Call(env.Global(), {results.error, results.value});
  }

 public:
  LoadWorker(Napi::Function completion_callback, Napi::Function progress_callback,
             std::shared_ptr<TextBufferState> owner, TextBuffer::Snapshot *snapshot,
             string &&file_name, string &&encoding_name, bool force, bool compute_patch) :
    AsyncWorker(completion_callback, "TextBuffer.load"),
    loader(owner, progress_callback, snapshot, std::move(file_name), std::move(encoding_name), force, compute_patch, false),
    has_progress{!progress_callback.IsEmpty()},
    last_percent{-1} {
    Init(progress_callback);
  }

  LoadWorker(Napi::Function completion_callback, Napi::Function progress_callback,
             std::shared_ptr<TextBufferState> owner, TextBuffer::Snapshot *snapshot,
             Text &&text, bool force, bool compute_patch) :
    AsyncWorker(completion_callback, "TextBuffer.load"),
    loader(owner, progress_callback, snapshot, std::move(text), force, compute_patch),
    has_progress{!progress_callback.IsEmpty()},
    last_percent{-1} {
    Init(progress_callback);
  }

  void Execute() override {
    loader.Execute([this](size_t percent_done) {
      if (has_progress && static_cast<int>(percent_done) != last_percent) {
        last_percent = static_cast<int>(percent_done);
        tsfn.NonBlockingCall(new ProgressItem{this, percent_done}, [](Napi::Env env, Napi::Function, ProgressItem *item) {
          std::unique_ptr<ProgressItem> guard(item);
          if (env != nullptr) item->worker->loader.CallProgressCallback(env, item->percent);
        });
      }
    });
  }

  void OnOK() override {
    if (!has_progress) {
      Complete(Env());
      return;
    }

    // Queue the completion behind any pending progress notifications.
    napi_status status = tsfn.NonBlockingCall(this, [](Napi::Env env, Napi::Function, LoadWorker *worker) {
      std::unique_ptr<LoadWorker> guard(worker);
      if (env != nullptr) worker->Complete(env);
    });
    tsfn.Release();
    if (status != napi_ok) Complete(Env());
  }

  void OnError(const Napi::Error &error) override {
    if (has_progress) tsfn.Release();
    Napi::AsyncWorker::OnError(error);
  }

 private:
  void Init(Napi::Function progress_callback) {
    if (has_progress) {
      tsfn = Napi::ThreadSafeFunction::New(Env(), progress_callback, "TextBuffer.load.progress", 0, 1);
      // The completion is routed through the tsfn, which also deletes the worker.
      SuppressDestruct();
    }
  }
};

Napi::Value TextBufferWrapper::load_sync(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();

  if (text_buffer.is_modified()) return env.Null();

  string file_path = info[0].ToString().Utf8Value();
  string encoding_name = info[1].ToString().Utf8Value();

  Napi::Function progress_callback;
  if (info[2].IsFunction()) progress_callback = info[2].As<Napi::Function>();

  Loader worker(
    state,
    progress_callback,
    text_buffer.create_snapshot(),
    std::move(file_path),
    std::move(encoding_name),
    false,
    true,
    true
  );

  worker.Execute([&worker, env](size_t percent_done) {
    worker.CallProgressCallback(env, percent_done);
  });

  Loader::Result results = worker.Finish(env);
  worker.RethrowProgressError();
  if (results.error.IsNull()) {
    return results.value;
  } else {
    throw Napi::Error(env, results.error);
  }
}

Napi::Value TextBufferWrapper::load(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();

  bool force = info[2].IsBoolean() && info[2].As<Napi::Boolean>().Value();
  bool compute_patch = !(info[3].IsBoolean() && !info[3].As<Napi::Boolean>().Value());

  Napi::Function completion_callback = callback_from_js(info[0]);

  if (!force && text_buffer.is_modified()) {
    completion_callback.Call(env.Global(), {env.Null(), env.Null()});
    return env.Undefined();
  }

  Napi::Function progress_callback;
  if (info[1].IsFunction()) progress_callback = info[1].As<Napi::Function>();

  LoadWorker *worker;
  if (info[4].IsString()) {
    string file_path = info[4].ToString().Utf8Value();
    string encoding_name = info[5].ToString().Utf8Value();

    worker = new LoadWorker(
      completion_callback,
      progress_callback,
      state,
      text_buffer.create_snapshot(),
      std::move(file_path),
      std::move(encoding_name),
      force,
      compute_patch
    );
  } else {
    TextWriter *text_writer = TextWriter::from_js(info[4]);
    worker = new LoadWorker(
      completion_callback,
      progress_callback,
      state,
      text_buffer.create_snapshot(),
      text_writer->get_text(),
      force,
      compute_patch
    );
  }

  worker->Queue();
  return env.Undefined();
}

class BaseTextComparisonWorker : public Napi::AsyncWorker {
  std::shared_ptr<TextBufferState> owner;
  std::unique_ptr<TextBuffer::Snapshot> snapshot;
  string file_name;
  string encoding_name;
  optional<Error> error;
  bool result;

 public:
  BaseTextComparisonWorker(Napi::Function completion_callback, std::shared_ptr<TextBufferState> owner,
                           string &&file_name, string &&encoding_name) :
    AsyncWorker(completion_callback, "TextBuffer.baseTextMatchesFile"),
    owner{owner},
    snapshot{owner->text_buffer.create_snapshot()},
    file_name{std::move(file_name)},
    encoding_name{std::move(encoding_name)},
    result{false} {}

  void Execute() override {
    u16string file_contents = load_file(file_name, encoding_name, &error, [](size_t progress) {});
    const Text &base_text = snapshot->base_text();
    result = file_contents.size() == base_text.content.size() &&
      std::equal(file_contents.begin(), file_contents.end(), base_text.begin());
  }

  void OnOK() override {
    Napi::Env env = Env();
    snapshot.reset();
    if (error) {
      Callback().Call(env.Global(), {error_to_js(env, *error, encoding_name, file_name)});
    } else {
      Callback().Call(env.Global(), {env.Null(), Napi::Boolean::New(env, result)});
    }
  }
};

Napi::Value TextBufferWrapper::base_text_matches_file(const Napi::CallbackInfo &info) {
  Napi::Env env = info.Env();
  Napi::Function callback = callback_from_js(info[0]);

  if (info[1].IsString()) {
    string file_path = info[1].ToString().Utf8Value();
    string encoding_name = info[2].ToString().Utf8Value();

    (new BaseTextComparisonWorker(callback, state, std::move(file_path), std::move(encoding_name)))->Queue();
  } else {
    u16string file_contents = TextWriter::from_js(info[1])->get_text();
    const Text &base_text = text_buffer.base_text();
    bool result = file_contents.size() == base_text.content.size() &&
      std::equal(file_contents.begin(), file_contents.end(), base_text.begin());
    callback.Call(env.Global(), {env.Null(), Napi::Boolean::New(env, result)});
  }
  return env.Undefined();
}

class SaveWorker : public Napi::AsyncWorker {
  std::shared_ptr<TextBufferState> owner;
  std::unique_ptr<TextBuffer::Snapshot> snapshot;
  string file_name;
  string encoding_name;
  optional<Error> error;

 public:
  SaveWorker(Napi::Function completion_callback, std::shared_ptr<TextBufferState> owner,
             string &&file_name, string &&encoding_name) :
    AsyncWorker(completion_callback, "TextBuffer.save"),
    owner{owner},
    snapshot{owner->text_buffer.create_snapshot()},
    file_name{file_name},
    encoding_name(encoding_name) {}

  void Execute() override {
    auto conversion = transcoding_to(encoding_name.c_str());
    if (!conversion) {
      error = Error{INVALID_ENCODING, nullptr};
      return;
    }

    FILE *file = open_file(file_name, "wb+");
    if (!file) {
      error = Error{errno, "open"};
      return;
    }

    vector<char> output_buffer(CHUNK_SIZE);
    for (TextSlice &chunk : snapshot->chunks()) {
      if (!conversion->encode(
        chunk.text->content,
        chunk.start_offset(),
        chunk.end_offset(),
        file,
        output_buffer
      )) {
        error = Error{errno, "write"};
        fclose(file);
        return;
      }
    }

    fclose(file);
  }

  void OnOK() override {
    Napi::Env env = Env();
    Napi::Value argument;
    if (error) {
      argument = error_to_js(env, *error, encoding_name, file_name);
    } else {
      snapshot->flush_preceding_changes();
      argument = env.Null();
    }
    snapshot.reset();
    Callback().Call(env.Global(), {argument});
  }
};

Napi::Value TextBufferWrapper::save(const Napi::CallbackInfo &info) {
  string file_path = info[0].ToString().Utf8Value();
  string encoding_name = info[1].ToString().Utf8Value();
  Napi::Function completion_callback = callback_from_js(info[2]);

  (new SaveWorker(completion_callback, state, std::move(file_path), std::move(encoding_name)))->Queue();
  return info.Env().Undefined();
}

Napi::Value TextBufferWrapper::serialize_changes(const Napi::CallbackInfo &info) {
  vector<uint8_t> output;
  Serializer serializer(output);
  text_buffer.serialize_changes(serializer);
  return Napi::Buffer<uint8_t>::Copy(info.Env(), output.data(), output.size());
}

Napi::Value TextBufferWrapper::deserialize_changes(const Napi::CallbackInfo &info) {
  if (is_uint8_array(info[0])) {
    auto array = info[0].As<Napi::Uint8Array>();
    const uint8_t *data = array.Data();
    vector<uint8_t> input(data, data + array.ByteLength());
    Deserializer deserializer(input);
    text_buffer.deserialize_changes(deserializer);
  }
  return info.Env().Undefined();
}

void TextBufferWrapper::reset(const Napi::CallbackInfo &info) {
  text_buffer.reset(string_conversion::string_from_js(info[0]));
}

Napi::Value TextBufferWrapper::base_text_digest(const Napi::CallbackInfo &info) {
  std::stringstream stream;
  stream <<
    std::setfill('0') <<
    std::setw(2 * sizeof(size_t)) <<
    std::hex <<
    text_buffer.base_text().digest();
  return Napi::String::New(info.Env(), stream.str());
}

Napi::Value TextBufferWrapper::get_snapshot(const Napi::CallbackInfo &info) {
  return TextBufferSnapshotWrapper::new_instance(info.Env(), state, text_buffer.create_snapshot());
}

Napi::Value TextBufferWrapper::dot_graph(const Napi::CallbackInfo &info) {
  return Napi::String::New(info.Env(), text_buffer.get_dot_graph());
}

void TextBufferWrapper::cancel_queued_workers() {
  // Cancelling doesn't remove entries from the set while we iterate; a
  // worker's destructor only erases itself later, so iterate over a copy.
  auto workers = state->outstanding_workers;
  for (auto worker : workers) {
    worker->CancelIfQueued();
  }
  state->outstanding_workers.clear();
}
