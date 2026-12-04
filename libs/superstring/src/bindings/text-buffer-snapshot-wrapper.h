#ifndef SUPERSTRING_TEXT_BUFFER_SNAPSHOT_WRAPPER_H
#define SUPERSTRING_TEXT_BUFFER_SNAPSHOT_WRAPPER_H

#include <napi.h>
#include <string>
#include <utility>
#include <vector>
#include <memory>
#include "text-buffer.h"
#include "text-buffer-wrapper.h"

// A handle on a TextBuffer::Snapshot, returned by TextBuffer#getSnapshot().
// Note: unlike the nan-based implementation, other native modules can no
// longer unwrap this object through a V8 internal field; see PATCHES.md.
class TextBufferSnapshotWrapper : public Napi::ObjectWrap<TextBufferSnapshotWrapper> {
public:
  static void init(Napi::Env);

  // Takes ownership of `snapshot`.
  static Napi::Value new_instance(Napi::Env, std::shared_ptr<TextBufferState> owner, TextBuffer::Snapshot *snapshot);

  explicit TextBufferSnapshotWrapper(const Napi::CallbackInfo &info);
  ~TextBufferSnapshotWrapper();

  inline const std::vector<std::pair<const char16_t *, uint32_t>> *slices() {
    return &slices_;
  }

private:
  void destroy(const Napi::CallbackInfo &info);

  // Declared first so it is released last (the snapshot needs the buffer alive).
  std::shared_ptr<TextBufferState> owner;
  TextBuffer::Snapshot *snapshot;
  std::vector<std::pair<const char16_t *, uint32_t>> slices_;
};

#endif // SUPERSTRING_TEXT_BUFFER_SNAPSHOT_WRAPPER_H
