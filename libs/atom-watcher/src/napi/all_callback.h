#ifndef ALL_CALLBACK_H
#define ALL_CALLBACK_H

#include <forward_list>
#include <functional>
#include <list>
#include <memory>
#include <napi.h>

#include "../result.h"
#include "async_callback.h"
#include "functional_callback.h"

class AllCallback
{
public:
  static std::shared_ptr<AllCallback> create(Napi::Env env, std::unique_ptr<AsyncCallback> &&done);

  ~AllCallback() = default;

  std::unique_ptr<AsyncCallback> create_callback(const char *async_name);

  void set_result(Result<> &&r);

  void fire_if_empty(bool sync);

  AllCallback(const AllCallback &) = delete;
  AllCallback(AllCallback &&) = delete;
  AllCallback &operator=(const AllCallback &) = delete;
  AllCallback &operator=(AllCallback &&) = delete;

private:
  AllCallback(Napi::Env env, std::unique_ptr<AsyncCallback> &&done);

  void callback_complete(size_t callback_index, const Napi::CallbackInfo &info);

  Napi::Env env;
  std::unique_ptr<AsyncCallback> done;
  bool fired;
  size_t total;
  size_t remaining;

  std::forward_list<FnCallback> functions;

  // First error seen, if any. References can only hold objects; non-object errors are wrapped in an Error.
  bool has_error;
  Napi::ObjectReference error;
  Napi::Reference<Napi::Array> results;

  std::list<std::shared_ptr<AllCallback>>::iterator me;

  // Deliberately never destroyed: the persistent handles inside must not be released after the environment is gone.
  static std::list<std::shared_ptr<AllCallback>> &retained();
};

#endif
