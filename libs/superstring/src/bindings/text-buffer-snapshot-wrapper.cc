#include "text-buffer.h"
#include "text-buffer-wrapper.h"
#include "text-buffer-snapshot-wrapper.h"
#include "addon-data.h"

struct PendingSnapshot {
  std::shared_ptr<TextBufferState> owner;
  TextBuffer::Snapshot *snapshot;
};
static thread_local PendingSnapshot *pending_snapshot = nullptr;

void TextBufferSnapshotWrapper::init(Napi::Env env) {
  Napi::Function constructor = DefineClass(env, "Snapshot", {
    InstanceMethod<&TextBufferSnapshotWrapper::destroy>("destroy", napi_default_method),
  });
  addon_data(env)->snapshot_ctor = Napi::Persistent(constructor);
}

TextBufferSnapshotWrapper::TextBufferSnapshotWrapper(const Napi::CallbackInfo &info) :
  Napi::ObjectWrap<TextBufferSnapshotWrapper>(info),
  snapshot{nullptr} {
  PendingSnapshot *pending = pending_snapshot;
  pending_snapshot = nullptr;
  if (pending) {
    snapshot = pending->snapshot;
    pending->snapshot = nullptr;
    slices_ = snapshot->primitive_chunks();
    owner = pending->owner;
  }
}

TextBufferSnapshotWrapper::~TextBufferSnapshotWrapper() {
  if (snapshot) delete snapshot;
}

Napi::Value TextBufferSnapshotWrapper::new_instance(
  Napi::Env env, std::shared_ptr<TextBufferState> owner, TextBuffer::Snapshot *snapshot
) {
  PendingSnapshot pending{owner, snapshot};
  pending_snapshot = &pending;
  Napi::Object result;
  try {
    result = addon_data(env)->snapshot_ctor.New({});
  } catch (...) {
    pending_snapshot = nullptr;
    delete pending.snapshot;
    throw;
  }
  return result;
}

void TextBufferSnapshotWrapper::destroy(const Napi::CallbackInfo &) {
  if (snapshot) {
    delete snapshot;
    snapshot = nullptr;
  }
}
