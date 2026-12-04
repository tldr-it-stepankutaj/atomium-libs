# Patched copy of `oniguruma` 7.2.1 (MIT, see LICENSE.md)

Upstream (atom/node-oniguruma) is archived and does not build against current
Node/Electron. Changes made for Atomium:

- `src/onig-scanner.cc`: `context->GetIsolate()` (removed from V8) ->
  `v8::Isolate::GetCurrent()`.
- `binding.gyp`: compile with `-std=c++20` (current V8 headers require C++20).

Wired in through `overrides` in the root and `apm/` `package.json`.
