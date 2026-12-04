#include <algorithm>
#include <functional>
#include <list>
#include <memory>
#include <napi.h>
#include <utility>
#include <vector>

#include "all_callback.h"
#include "async_callback.h"
#include "functional_callback.h"

using std::bind;
using std::list;
using std::move;
using std::shared_ptr;
using std::unique_ptr;
using std::placeholders::_1;

list<shared_ptr<AllCallback>> &AllCallback::retained()
{
  static auto *instance = new list<shared_ptr<AllCallback>>();
  return *instance;
}

shared_ptr<AllCallback> AllCallback::create(Napi::Env env, unique_ptr<AsyncCallback> &&done)
{
  shared_ptr<AllCallback> created(new AllCallback(env, move(done)));
  list<shared_ptr<AllCallback>> &all = retained();
  all.emplace_front(created);
  all.front()->me = all.begin();
  return all.front();
}

AllCallback::AllCallback(Napi::Env env, unique_ptr<AsyncCallback> &&done) :
  env{env},
  done(move(done)),
  fired{false},
  total{0},
  remaining{0},
  has_error{false},
  results(Napi::Persistent(Napi::Array::New(env, 0))),
  me{retained().end()}
{
  //
}

unique_ptr<AsyncCallback> AllCallback::create_callback(const char *async_name)
{
  size_t index = total;
  functions.emplace_front(bind(&AllCallback::callback_complete, this, index, _1));

  total++;
  remaining++;

  return fn_callback(env, async_name, functions.front());
}

void AllCallback::set_result(Result<> &&r)
{
  if (r.is_ok()) return;

  if (!has_error) {
    Napi::HandleScope scope(env);
    error = Napi::Persistent(Napi::Error::New(env, r.get_error()).Value());
    has_error = true;
  }
}

void AllCallback::fire_if_empty(bool sync)
{
  if (remaining > 0) return;
  if (fired) return;
  fired = true;

  // Take the AllCallback off the retained list however `done` behaves, but keep it alive until we return.
  shared_ptr<AllCallback> keep_alive = *me;
  retained().erase(me);

  Napi::HandleScope scope(env);
  std::vector<napi_value> argv = {has_error ? error.Value() : env.Undefined(), results.Value()};
  if (sync) {
    done->SyncCall(argv);
  } else {
    done->Call(argv);
  }
}

void AllCallback::callback_complete(size_t callback_index, const Napi::CallbackInfo &info)
{
  Napi::HandleScope scope(env);
  Napi::Value err = info.Length() > 0 ? info[0] : env.Undefined();

  if (!err.IsNull() && !err.IsUndefined()) {
    if (!has_error) {
      Napi::Object err_object = err.IsObject() ? err.As<Napi::Object>() : Napi::Error::New(env, err.ToString()).Value();
      error = Napi::Persistent(err_object);
      has_error = true;
    }
  }

  size_t rest_length = info.Length() > 1 ? info.Length() - 1 : 0;
  Napi::Array rest = Napi::Array::New(env, rest_length);
  for (size_t i = 1; i < info.Length(); i++) {
    rest.Set(static_cast<uint32_t>(i - 1), info[i]);
  }

  results.Value().Set(static_cast<uint32_t>(callback_index), rest);

  remaining--;

  fire_if_empty(false);
}
