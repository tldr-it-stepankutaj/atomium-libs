# tree-sitter 0.17.1-atomium.1 (Atomium fork DeeDeeG/node-tree-sitter @ bb298eaa)

Tarball: `tree-sitter-0.17.1-atomium.1.tgz` (name `tree-sitter`, version stays 0.17.1; the vendored C core is included, no submodule/git needed).

## Changes
- `package.json`: removed all devDependencies (prebuild, mocha, chai, superstring, git tree-sitter-javascript) and the `prebuild*`/`test` scripts; removed `prebuild-install` dependency; `install` = `node-gyp rebuild`; `nan` -> `^2.22.0`; added `files` whitelist (index.js, d.ts, binding.gyp, src, vendor/tree-sitter/lib, vendor/superstring, LICENSE) so vendored C sources ship (no tests, no CLI/rust parts of the submodule).
- `binding.gyp`: `-std=c++20`, xcode `CLANG_CXX_LANGUAGE_STANDARD=c++20`, MSVC `/std:c++20`, mac deployment target 10.9 -> 10.15 (libc++ for C++20). The C core stays `-std=c99` and is NOT upgraded (ABI 0.17-era; grammars at ABI 11-12 load).
- `src/conversions.cc`: `Persistent::Reset(Persistent<..>(..))` -> `Reset(Local)`; `pointTransferArray` ArrayBuffer is now allocated by V8 (`ArrayBuffer::New(isolate, size)`, pointer from `Data()`, kept alive with a Persistent). Reason: `ArrayBuffer::New(isolate, void*, size)` was removed, and `NewBackingStore(void*)` ABORTS in Electron (V8 sandbox on: "ArrayBuffer backing stores must be allocated inside the sandbox").
- `src/node.cc`: same change for `nodeTransferArray` (regrown on demand; old buffer is released by GC instead of manual free, which also removes a latent use-after-free). `String::WriteUtf8` replaced by `Nan::Utf8String`.
- `src/parser.cc`: `String::Write(...,NO_NULL_TERMINATION)` -> new `Write(isolate, offset, length, buf)` (void return, length clamped to remaining chars); `Function::CreationContext()` -> `GetCreationContextChecked(isolate)`.
- `src/logger.cc`: `CreationContext()` -> `GetCreationContextChecked(isolate)`.
- `vendor/superstring/text-buffer-snapshot-wrapper.h` unchanged (vendored copy of superstring's header; class layout must match the installed superstring, verified with patched superstring-2.4.4-atomium.1). superstring is intentionally NOT a dependency (the app supplies the TextBuffer).
- API (index.js, .d.ts) untouched. `language.query` / `setIncludedRanges` don't exist in this fork; includedRanges is a parse option (as before).

## Verification (Electron 45.6.0 as node, arm64 macOS)
Fresh project, env npm_config_runtime=electron/target=45.6.0/disturl/arch=arm64, `npm install file:tree-sitter...tgz file:superstring-2.4.4-atomium.1.tgz tree-sitter-javascript@0.15.2 tree-sitter-python@0.17.1`: all build. Script (t.js) checked: parse + toString, tree.edit + incremental reparse, `Parser.Query` captures/matches (incl. non-ASCII offsets), includedRanges option, TreeCursor, python grammar, setLogger, 2000-statement parse with node transfer buffer growth, `parseTextBufferSync`, async `parseTextBuffer` (incl. syncTimeoutMicros=1 -> Promise path through the AsyncWorker, 20000 statements). All passed.

## Residual risks
- Not built/tested on Linux or Windows (flags added for MSVC /std:c++20 untested; gcc `-std=c++20` is standard).
- Not run inside a full Electron renderer/main process, only ELECTRON_RUN_AS_NODE.
- Async parse worker thread uses a TextBuffer snapshot's raw slices; relies on struct layout of superstring's TextBufferSnapshotWrapper (same as before).
- Old Electron/Node versions are no longer supported by these V8 API changes (Electron 45 target only).
