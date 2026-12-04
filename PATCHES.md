# Vendored, patched native modules

Upstream copies of these (archived `atom/*` repos) do not build against current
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

- `atom-nsfw-1.0.28-atomium.1.tgz`, `atom-watcher-1.3.5-atomium.1.tgz`,
  `atom-fuzzy-native-1.2.1-atomium.1.tgz`, `superstring-2.4.4-atomium.1.tgz`,
  `spellchecker-3.7.1-atomium.1.tgz`, `tree-sitter-0.17.1-atomium.1.tgz`
- `keytar` is not vendored: it is overridden to the maintained 7.9.0 (N-API).

## github-0.36.10-atomium.3.tgz
`atom/github` @ 2053290 (not on npm). Repacked without `devDependencies`
(old `electron-mksnapshot@9` refuses to install on arm64) and without the
`postinstall` script (`redownload-electron-bins`). Source otherwise unchanged;
`keytar` raised to ^7.9.0 (N-API); its own `atomTranspilers` (`@atom/babel7-transpiler`) still compiles it at load.

## Electron 45 / Node 24 runtime patches (github, tree-view)
- `github-0.36.10-atomium.3.tgz` (on top of atomium.2):
  - `lib/worker-manager.js`: hidden window uses `contextIsolation: false, sandbox: false` (`enableRemoteModule` no longer exists).
  - `lib/renderer.html`: defines the `electron.remote` shim (`@electron/remote`) and adds `app.asar/node_modules` to `NODE_PATH` (this file is loaded from `app.asar.unpacked`, so its deps would not resolve otherwise).
  - `lib/worker.js`: `ipc.sendTo` / `event.sender.sendTo` (removed in Electron) replaced by `managerWebContents.send`.
  - Needs the whole package unpacked from the asar (`script/lib/package-application.js`) and `@electron/remote` enabled for every web contents (`src/main-process/start.ts`).
- `tree-view-0.229.1-atomium.1.tgz` (`atom/tree-view` @ bc42868): `fs.Stats` date fields (`atime`, `mtime`, ...) are prototype getters in Node >= 22, so `_.pick(stats, _.keys(stats))` dropped them and `.getTime()` threw. `lib/tree-view.coffee` and `lib/directory.js` read the dates from the original stats object.
