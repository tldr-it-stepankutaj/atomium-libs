# spellchecker 3.7.1-atomium.1 (Electron 45.6.0, macOS arm64)

Tarball: spellchecker-3.7.1-atomium.1.tgz (package version stays 3.7.1).

## Changes
- binding.gyp: `-std=c++11` -> `c++20` (cflags_cc, CLANG_CXX_LANGUAGE_STANDARD); added MSVC `/std:c++20` via msvs_settings in the OS=="win" branch. Why: current V8 headers need C++20.
- src/main.cc: `String::Write(isolate, buf)` -> `String::WriteV2(isolate, 0, len, buf)` (CheckSpelling, CheckSpellingAsync); old Write removed from V8. Removed `exports->GetIsolate()` (removed API) and use `Nan::GetCurrentContext()`.
- src/worker.cc: `callback->Call(2, argv)` -> `Nan::Call(*callback, 2, argv)` (the old overload was removed in recent nan).
- package.json: added `"install": "node-gyp rebuild"`; nan `^2.14.0` -> `^2.22.0`. (Published package had no git-submodule/yarn scripts; the vendored hunspell is already in the tarball.)
- Untouched: lib/spellchecker.js, all backends (mac .mm, hunspell, win, linux). The `Set(context,...)` calls already had the new-style signatures; the "too few arguments" errors came from the old Write.
- Pre-existing quirk kept as-is: GetAvailableDictionaries shadows `path` (arg is ignored).

## Verification
Installed the tgz into a fresh project with npm_config_runtime=electron, target=45.6.0, disturl, arch=arm64 (it compiled via the `install` script), then ran under Electron-as-node:
- isMisspelled('helllo') true, isMisspelled('hello') false
- getCorrectionsForMisspelling('helllo') -> ['hello', "he'll"]
- checkSpelling('hello wrrld') -> [{start:6,end:11}]
- getAvailableDictionaries() returned the NSSpellChecker list (en, en_CA, ... 44 entries)
- add('wrrld') -> not misspelled; remove('wrrld') -> misspelled again
- checkSpellingAsync('hello wrrld') -> [{start:6,end:11}]
- Module-level exports (isMisspelled, checkSpelling) work. Export shape: `require('spellchecker')` has `Spellchecker`, `setDictionary`, `add`, `remove`, etc. plus USE_* constants.
- Tarball contents checked: 77 files, no build/ or node_modules.

## Residual risks
- Linux (hunspell) and Windows (spellchecker_win.cc, transcoder_win.cc) were NOT compiled. Only shared files main.cc/worker.cc were changed, with portable APIs; Windows backend may have its own issues with C++20 (e.g. deprecated codecvt/char8_t) that are untested.
- The hunspell backend (ALWAYS_USE_HUNSPELL) was not exercised on macOS.
- npm 11+ prints an "install-scripts not covered by allowScripts" warning; the build still ran in the test, but consumers with `--ignore-scripts` must run `node-gyp rebuild` / electron-rebuild.
- Arm64-only build tested; no x64 or universal build.
