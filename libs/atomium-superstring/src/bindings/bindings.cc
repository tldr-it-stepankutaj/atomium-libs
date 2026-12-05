#include <napi.h>
#include "addon-data.h"
#include "marker-index-wrapper.h"
#include "patch-wrapper.h"
#include "range-wrapper.h"
#include "point-wrapper.h"
#include "text-writer.h"
#include "text-reader.h"
#include "text-buffer-wrapper.h"
#include "text-buffer-snapshot-wrapper.h"

static Napi::Object Init(Napi::Env env, Napi::Object exports) {
  AddonData *data = new AddonData();
  env.SetInstanceData(data);
  data->set_ctor = Napi::Persistent(env.Global().Get("Set").As<Napi::Function>());
  data->regexp_ctor = Napi::Persistent(env.Global().Get("RegExp").As<Napi::Function>());

  PointWrapper::init(env);
  RangeWrapper::init(env);
  PatchWrapper::init(env, exports);
  MarkerIndexWrapper::init(env, exports);
  TextBufferWrapper::init(env, exports);
  TextWriter::init(env, exports);
  TextReader::init(env, exports);
  TextBufferSnapshotWrapper::init(env);
  return exports;
}

NODE_API_MODULE(superstring, Init)
