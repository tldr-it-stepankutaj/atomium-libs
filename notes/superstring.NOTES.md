# superstring 2.4.4 -> superstring-2.4.4-atomium.1.tgz (Electron 45.6.0, macOS arm64)

Version stays 2.4.4 (so `^2.4.4` resolves); only the file name carries the suffix.

## Changes
- binding.gyp: `-std=c++11` -> `-std=c++20` (cflags_cc), `CLANG_CXX_LANGUAGE_STANDARD` c++11 -> c++20, added MSVC `msvs_settings/VCCLCompilerTool/AdditionalOptions: /std:c++20` in the win branch of target_defaults. (Electron/V8 headers need C++20.)
- src/core/encoding-conversion.cc: `iconv_close(data)` and `static_cast<iconv_t *>(data)` -> `static_cast<iconv_t>(data)`. New macOS SDK made iconv_t a typed pointer (`__tag_iconv_t *`) so void* no longer converts implicitly. Also correct on glibc/win-iconv (iconv_t is void*/pointer there).
- src/bindings/text-buffer-wrapper.cc: `ArrayBuffer::GetContents().Data()` -> `ArrayBuffer::Data()` (2 places); `Function::CreationContext()->Global()` -> `Nan::GetCurrentContext()->Global()` (2 places; used only as `this` for callback invocation).
- src/bindings/string-conversion.cc, text-writer.cc: removed `String::Write(..., WriteOptions::NO_NULL_TERMINATION)` replaced by `String::WriteV2(isolate, 0, length, buf)` (no null terminator, same semantics). The old `#if NODE_MAJOR_VERSION` isolate hack is gone.
- src/bindings/text-writer.cc (behavior bug fix, pre-existing): `Nan::To<String>(buffer)` succeeds for Buffers (UTF-8 coercion), so `TextBuffer.load(stream, {encoding})` with Buffer chunks mis-decoded non-UTF8 data. Now guarded with `info[0]->IsString()`. Verified: stream load of iso-8859-2 now correct.
- package.json: removed `prepublishOnly` (git submodule update); added `"install": "node-gyp rebuild"`; nan `^2.14.2` -> `^2.22.0`.
- No other V8 API breakage showed up (Nan::SetAccessor etc. compile fine through nan).
- Tarball excludes build/ and node_modules (packed from a clean tree; vendored pcre/win-iconv/libcxx sources are included, no submodules needed).

## Verification
Built with node-gyp 13.1 --runtime=electron --target=45.6.0 --arch=arm64, then fresh project:
`npm_config_runtime=electron npm_config_target=45.6.0 npm_config_disturl=https://electronjs.org/headers npm_config_arch=arm64 npm install file:...tgz`, loaded with ELECTRON_RUN_AS_NODE=1 Electron 45.6.0. Exercised: TextBuffer ctor/setText/getText/getLineCount/setTextInRange/findSync; save+load round trips for iso-8859-2, windows-1250, utf16le, utf8 (iconv path); stream load with iso-8859-2; MarkerIndex insert/findIntersecting/getRange; Patch splice/getChanges/serialize/deserialize. All correct. Not run: upstream mocha/native test suites.

## Risks / notes
- npm >= 11.21 blocks dependency install scripts by default: the consuming project needs `"allowScripts": {"superstring": true}` in package.json (npm warns otherwise; it built in my test project with that entry). Or use electron-rebuild / `npm rebuild`.
- Linux and Windows not compiled. Windows: /std:c++20 flag and win-iconv (`WINICONV_CONST=`) untested with new toolchains; vendored win_iconv/pcre 10.23 C code may warn. Linux: only trivial changes, glibc iconv signature matches.
- WriteV2 requires Electron >= the V8 that introduced it (present in 45); not backward compatible with Electron 11.
- Compilation emits many warnings (unqualified std::move etc.), harmless.
