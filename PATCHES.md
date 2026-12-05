# Vendored, patched native modules

Upstream copies of these (archived `atomium/*` repos) do not build against current
Node / Electron / macOS SDKs. They are committed as tarballs because npm
builds `file:` *directories* in place (where `nan` cannot be resolved), but
unpacks `.tgz` files into `node_modules` like normal packages.

## oniguruma-7.2.1.tgz
- `src/onig-scanner.cc`: `context->GetIsolate()` (removed from V8) -> `v8::Isolate::GetCurrent()`.
- `binding.gyp`: `-std=c++20` (current V8 headers require C++20).

## git-utils-5.7.3.tgz
- `deps/libgit2/deps/zlib/zutil.h`: removed the `#define fdopen(fd,mode) NULL` stub for `TARGET_OS_MAC` (breaks `<stdio.h>` in new SDKs).
- `binding.gyp`: `-std=c++20`.
- `package.json`: dropped the `prepare` script (`git submodule update`); sources are already included.

Wired in through direct dependencies + `overrides` (`$name`) in the root and `apm/` `package.json`.
To change a patch: unpack the tgz, edit, `npm pack`, replace the file.

## Electron 45 native module patches
Per-module change lists (what, why, how verified, residual risks) are in
`vendor/notes/*.NOTES.md`. All were built and loaded under Electron 45.6.0 on
macOS arm64 only; Linux and Windows branches are NOT compiled/tested yet.

- `atomium-nsfw-1.0.28-atomium.1.tgz`, `atomium-watcher-1.3.5-atomium.1.tgz`,
  `atomium-fuzzy-native-1.2.1-atomium.1.tgz`, `superstring-2.4.4-atomium.1.tgz`,
  `spellchecker-3.7.1-atomium.1.tgz`, `tree-sitter-0.17.1-atomium.1.tgz`
- `keytar` is not vendored: it is overridden to the maintained 7.9.0 (N-API).

## github-0.36.10-atomium.3.tgz
`atom/github` @ 2053290 (not on npm). Repacked without `devDependencies`
(old `electron-mksnapshot@9` refuses to install on arm64) and without the
`postinstall` script (`redownload-electron-bins`). Source otherwise unchanged;
`keytar` raised to ^7.9.0 (N-API); its own `atomiumTranspilers` (`@atom/babel7-transpiler`) still compiles it at load.

## Electron 45 / Node 24 runtime patches (github, tree-view)
- `github-0.36.10-atomium.3.tgz` (on top of atomium.2):
  - `lib/worker-manager.js`: hidden window uses `contextIsolation: false, sandbox: false` (`enableRemoteModule` no longer exists).
  - `lib/renderer.html`: defines the `electron.remote` shim (`@electron/remote`) and adds `app.asar/node_modules` to `NODE_PATH` (this file is loaded from `app.asar.unpacked`, so its deps would not resolve otherwise).
  - `lib/worker.js`: `ipc.sendTo` / `event.sender.sendTo` (removed in Electron) replaced by `managerWebContents.send`.
  - Needs the whole package unpacked from the asar (`script/lib/package-application.js`) and `@electron/remote` enabled for every web contents (`src/main-process/start.ts`).
- `tree-view-0.229.1-atomium.1.tgz` (`atom/tree-view` @ bc42868): `fs.Stats` date fields (`atime`, `mtime`, ...) are prototype getters in Node >= 22, so `_.pick(stats, _.keys(stats))` dropped them and `.getTime()` threw. `lib/tree-view.coffee` and `lib/directory.js` read the dates from the original stats object.

## Linux / Windows compile fixes (found by the CI native job)
Verified: macOS arm64 (local), Linux (Debian trixie, GCC 14, arm64, in Docker, all 8 native libs).
**Windows is verified only by CI** (cannot be built locally).
- `libs/atomium-oniguruma/binding.gyp`: GCC >= 14 makes `-Wincompatible-pointer-types` etc. hard errors in the old C of
  `regparse.c`; added `cflags_c: -Wno-error=incompatible-pointer-types / implicit-function-declaration / int-conversion` (linux).
- `libs/atomium-oniguruma/binding.gyp`: GCC >= 15 (Ubuntu 26.04 runner) defaults to C23, where `int (*f)()` means `(void)`, so
  `st.c` fails ("too many arguments to function"); added `-std=gnu17` to linux `cflags_c` (verified with `gcc:15` in Docker).
- `libs/atomium-superstring/src/core/{regex,patch,text,text-slice,text-buffer}.h`: added `#include <cstdint>` (`uint32_t` was undeclared with new libstdc++).
- `libs/atomium-fuzzy-native/src/MatcherBase.h`: added `#include <cstdint>` (`uint32_t`/`uint64_t` undeclared with GCC 15 / new libstdc++).
- `libs/atomium-watcher/src/worker/linux/cookie_jar.h`: the `Cookie(ChannelID, std::string&&, EntryKind)` declaration now carries `noexcept`
  like its definition (GCC 15: "different exception specifier").
- `libs/atomium-spellchecker/src/spellchecker_win.cc`: `std::wstring& wword = ToWString(word)` bound a temporary to a
  non-const reference (MSVC C2440) -> `std::wstring wword`.
- `libs/atomium-watcher/src/helper/windows/helper.h`: the 1-argument `windows_error_result` called the 2-argument overload
  declared after it (MSVC C2672); added a forward declaration with the default template argument.

## N-API migration (nan -> node-addon-api, prebuilt binaries)
Goal: one ABI-stable binary per platform/arch that works for every Node and Electron version
(no per-Electron rebuild, no V8 header breakage, no compiler needed on the user's machine).
Pattern (see `libs/atomium-fuzzy-native` as the reference):
- `src/binding.cpp` on `node-addon-api` (`NAPI_VERSION=8`, C++ exceptions on); `binding.gyp` without V8/C++20 flags.
- `lib/main.js` loads through `node-gyp-build` (`prebuilds/<platform>-<arch>/*.node`, fallback `build/Release`).
- `npm run build` = `prebuildify --napi --strip` (one binary per OS/arch, built in CI and shipped in the tarball);
  `package.json` has `"gypfile": false` so installing never runs `node-gyp rebuild`.
- Tests with `node --test` (also run under Electron: `ELECTRON_RUN_AS_NODE=1 electron test/x.test.js`), typings in `lib/main.d.ts`.
Migrated: `atomium-fuzzy-native` (verified on Node 26 and Electron 45.6.1, macOS arm64).
Upstream quirk kept: `Matcher` caches the previous query, so a changed `caseSensitive` between two identical queries yields stale results.
