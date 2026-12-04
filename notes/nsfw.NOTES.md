# @atomium/nsfw 1.0.28 -> atomium.1 (Electron 45.6.0, macOS arm64)

Tarball: atomium-nsfw-1.0.28-atomium.1.tgz (name/version in package.json unchanged).

## Changes
1. binding.gyp: `-std=c++14` -> `-std=c++20` (mac OTHER_CFLAGS, linux cflags); added MSVC `"AdditionalOptions": ["/std:c++20"]` to VCCLCompilerTool (Windows). Why: V8 in Electron 45 requires C++20.
2. binding.gyp: MACOSX_DEPLOYMENT_TARGET 10.7 -> 10.15. Why: C++20 libc++ needs a newer target (Electron 45 itself needs far newer macOS).
3. package.json: removed the `"prepare"` script (babel). Why: `npm pack`/git installs would fail as babel devDeps and js/src are not in the tarball; lib/src is already shipped precompiled. `compile`/`test` scripts left as is.

No C++ source changes were needed: the existing nan-based code (nan ^2.14 resolves to latest 2.x) compiled and linked cleanly against Electron 45.6.0 headers. Install script is implicit `node-gyp rebuild` (no prebuild-install / download URLs). Tarball contains everything needed (src, includes, lib, binding.gyp; no submodules).

## Verification
- Fresh project, `npm install file:...tgz` with npm_config_runtime=electron, target=45.6.0, disturl=https://electronjs.org/headers, arch=arm64: built build/Release/nsfw.node.
- Loaded with ELECTRON_RUN_AS_NODE (Node 24.23.0): `await nsfw(dir, cb, {debounceMS:100})`, start, create / append / rename / unlink file, stop. Events received (action codes CREATED 0, DELETED 1, MODIFIED 2, RENAMED 3): CREATED a.txt, CREATED a.txt, DELETED a.txt, CREATED b.txt, DELETED b.txt; start/stop worked, no errors. Test script: scratchpad/test-nsfw.js.

## Residual risks
- macOS FSEvents reports sticky flags, so a modify right after create shows as another CREATED and a rename is reported as DELETED+CREATED (old name / new name) rather than RENAMED; this is pre-existing nsfw behavior, not a regression (the first event of the run is also the watched dir's parent-dir creation event from FSEvents history). @atomium/watcher/Atomium code should not rely on RENAMED on macOS.
- Linux and Windows branches only had flags edited (/std:c++20, -std=c++20); not compiled here. Windows/Linux sources use plain libuv/std APIs, so low risk, but untested.
- Not signed/rebuilt for x64 or other Electron versions; node-gyp must be run per target.
