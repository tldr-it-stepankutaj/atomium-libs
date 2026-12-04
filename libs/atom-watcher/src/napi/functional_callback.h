#ifndef FUNCTIONAL_CALLBACK_H
#define FUNCTIONAL_CALLBACK_H

#include <functional>
#include <memory>
#include <napi.h>

#include "async_callback.h"

using FnCallback = std::function<void(const Napi::CallbackInfo &)>;

// The returned callback holds a pointer to `fn`, which must outlive it.
std::unique_ptr<AsyncCallback> fn_callback(Napi::Env env, const char *async_name, FnCallback &fn);

std::unique_ptr<AsyncCallback> noop_callback(Napi::Env env);

#endif
