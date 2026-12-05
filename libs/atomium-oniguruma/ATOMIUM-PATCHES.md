# Patched copy of `oniguruma` 7.2.1 (MIT, see LICENSE.md)

Upstream (atom/node-oniguruma) is archived and does not build against current Node/Electron.
Changes made for Atomium:

- Ported from `nan` to **N-API** (`node-addon-api`): one binary per platform/arch for every Node/Electron
  version; loaded through `node-gyp-build` (`prebuilds/`), `npm run build` = `prebuildify --napi --strip`.
  JS API unchanged. `OnigRegExp` throws `std::runtime_error` (converted to a JS `Error`) instead of calling V8.
- `OnigRegExp::Search` is guarded by a mutex (async workers and sync calls share one regex cache).
- `OnigScanner` now throws `TypeError` for a non-array argument (was undefined behavior); the async
  `_findNextMatch` also accepts an `OnigString`.
- `binding.gyp`: C++17, exceptions on, no V8 flags; C code builds as `gnu17` on Linux (GCC >= 15 defaults to C23).
