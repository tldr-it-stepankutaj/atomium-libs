# Patched copy of `git-utils` 5.7.3 (MIT, see LICENSE.md)

Does not build with current macOS SDKs / Node. Changes for Atomium:

- `deps/libgit2/deps/zlib/zutil.h`: removed the `#define fdopen(fd,mode) NULL`
  stub for `TARGET_OS_MAC`; it breaks `<stdio.h>` in new SDKs.
- `binding.gyp`: compile with `-std=c++20` (current V8 headers require C++20).

Wired in through `overrides` in the root and `apm/` `package.json`.
