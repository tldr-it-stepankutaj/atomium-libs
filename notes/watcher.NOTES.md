# @atomium/watcher 1.3.5 -> atomium.1 (Electron 45.6.0)

Nothing is vendored: nan was a plain dependency, and there are no submodules.

## Changes
- package.json: `nan` "2.14.1" -> "^2.22.0" (resolves to the latest 2.x). This fixes the AccessorSignature and `tag` errors.
- package.json: `install` is now plain `node-gyp rebuild`. The `prebuild-install` dependency (dead prebuilt-binary URLs) is removed.
- binding.gyp: `-std=c++11` -> `-std=c++20` (cflags_cc), and mac `CLANG_CXX_LANGUAGE_STANDARD` -> `c++20`. MSVC gets `/std:c++20` via AdditionalOptions in the Debug and Release configs. MACOSX_DEPLOYMENT_TARGET 10.9 -> 11.0.
- src/nan/functional_callback.cpp: the FnCallback pointer was passed through an ArrayBuffer backing store. `ArrayBuffer::Contents`, `GetContents()` and `ArrayBuffer::New(isolate, data, len)` are removed from V8. It now uses `v8::External`, read with `Value(v8::kExternalPointerTypeTagDefault)`. This also removes the heap `intptr_t` payload, which leaked if the callback was never invoked.
- No other V8 API breakage: the other sources already use context-taking Set. Build warnings remain (unqualified `move`, harmless).
- The JS API is unchanged.

## Verification
- `npm pack` -> atomium-watcher-1.3.5-atomium.1.tgz (137 files, no build output).
- Fresh project, `npm install file:...tgz` with npm_config_runtime=electron, target=45.6.0, disturl, arch=arm64: the install script built watcher.node.
- Run under ELECTRON_RUN_AS_NODE with a temp dir and `watchPath(dir, {recursive:true})`:
  - created, modified and renamed (with oldPath) events arrived.
  - The mkdir/create in a subdirectory and the delete also arrived.
  - `configure({mainLog: DISABLE})` and `status()` returned normally (worker thread "running", 1 subscription).
  - dispose worked.
- Not run: mocha test suite, Linux and Windows builds.

## Residual risks
- The `kExternalPointerTypeTagDefault` use requires a V8 that has the tag API (Electron 45 does). It will not compile on old Electron headers.
- Linux (inotify) and Windows backends were not compiled or tested. The only source change is in platform-independent code, and the `/std:c++20` flag is unverified on MSVC.
- node_modules sizes and the `fs-extra` / `event-kit` versions are unchanged.
