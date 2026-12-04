# Patched copy of `git-utils` 5.7.3 (MIT, see LICENSE.md)

Does not build with current macOS SDKs / Node. Changes for Atomium:

- `deps/libgit2/deps/zlib/zutil.h`: removed the `#define fdopen(fd,mode) NULL`
  stub for `TARGET_OS_MAC`; it breaks `<stdio.h>` in new SDKs.
- Ported from `nan`/V8 to N-API (`node-addon-api`, `NAPI_VERSION=8`, C++ exceptions on); `binding.gyp` has no V8/C++20 flags.
  Native module loaded via `node-gyp-build` (`prebuilds/`, built with `npm run build` = `prebuildify --napi --strip`).
  `src/git.js` moved to `lib/git.js`; tests are `node --test test/` (`test/fixtures` = old `spec/fixtures`); typings in `lib/git.d.ts`.

Consumers need no compiler: the tarball ships `prebuilds/<platform>-<arch>/`.
