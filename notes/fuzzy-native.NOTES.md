# @atomium/fuzzy-native 1.2.1-atomium.1 (Electron 45.6.0, macOS arm64)

Tarball: atomium-fuzzy-native-1.2.1-atomium.1.tgz (name/version unchanged; API unchanged).

## Changes
- binding.gyp: -std=c++17 -> c++20 (cflags_cc on Linux, OTHER_CPLUSPLUSFLAGS + CLANG_CXX_LANGUAGE_STANDARD on mac, `/std:c++20` via msvs_settings on Windows). Why: V8 15 headers need C++20. macOS MACOSX_DEPLOYMENT_TARGET 10.7 -> 12.0 (libc++ C++20 / Electron 45 minimum).
- src/binding.cpp (to_std_string): V8 15 removed `String::WriteUtf8(isolate, char*)`; now uses `WriteUtf8(isolate, buf, capacity, WriteFlags::kReplaceInvalidUtf8)` under `#if V8_MAJOR_VERSION >= 14`, old call kept otherwise. Flag preserves old lone-surrogate -> U+FFFD behavior. This was the only compile error; nothing else in the source needed changes (nan already used for the rest).
- package.json: `scripts.install` = `node-gyp rebuild` (original had none, so no prebuild-install); `gypfile: true`; nan `^2.14.2` -> `^2.22.0`.

## Verification
- `node-gyp@latest rebuild --runtime=electron --target=45.6.0 --arch=arm64`: builds clean.
- Fresh project, `npm install file:...tgz` with npm_config_runtime/target/disturl/arch env: built from source on install, loaded under ELECTRON_RUN_AS_NODE (Node 24.23.0).
- Exercised: Matcher(), setCandidates, addCandidates, removeCandidates, match with maxResults, recordMatchIndexes (e.g. "mjs" -> [4,9,10]), case-insensitive default, caseSensitive (MAIN -> none, Main -> lib/Main.js), smartCase, rootPath, unicode (fïle, emoji), lone surrogate, error paths (non-string query, non-uint32 id), 200k candidates query in ~1.3 ms.

## Residual risks
- Note API: constructor takes (ids, values) arrays or nothing (as before), not a plain string array.
- Not built on Linux/Windows; MSVC `/std:c++20` and cflags_cc untested there.
- The `V8_MAJOR_VERSION >= 14` threshold is a guess (new overload exists in V8 15); only tested against V8 15.
- Newer npm warns about install scripts needing approval (allowScripts); the script still ran. Native module must be rebuilt per Electron ABI.
- Deprecation-style compiler warnings remain (4 warnings, from nan/V8 headers), harmless.
- Source uses rand() for shuffling (unchanged).
