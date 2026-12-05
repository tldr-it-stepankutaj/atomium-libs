# atomium-libs

Node / native libraries that Atomium depends on and that are not Atomium packages (they are consumed through
`npm install`, not `apm install`). One folder per library in `libs/`:

text-buffer, git-utils, oniguruma, superstring, spellchecker, tree-sitter, @atomium/watcher, @atomium/nsfw, @atomium/fuzzy-native.

The native ones are the patched copies from `atomium/vendor/*.tgz` (unpacked); see `PATCHES.md` and `notes/`.
They were built for Electron 45 on macOS arm64 only. A pipeline that builds prebuilds for macOS, Linux and
Windows and publishes tarballs is NOT written yet.

## Build and publish

    npm run pack                    # all libs -> dist/<name>-<version>.tgz
    node script/build-native.js     # compile the native libs against Electron 45 on this machine

`.github/workflows/build-publish.yml`: every push/PR to `main` packs the libs and compiles the native ones on macOS,
Linux and Windows (Linux/Windows may fail, see `PATCHES.md`). Pushing a tag publishes the tarballs as a GitHub Release:

    git tag v1.0.0 && git push --tags

## GitHub Packages (npm)
Every push to `main` also publishes the libraries as `@tldr-it-stepankutaj/atomium-<name>` (e.g. `@tldr-it-stepankutaj/atomium-git-utils`,
`@atomium/watcher` -> `@tldr-it-stepankutaj/atomium-watcher`). Consume them with an npm alias, e.g. in `package.json`:
`"git-utils": "npm:@tldr-it-stepankutaj/atomium-git-utils@1.0.0"` plus `.npmrc`:
`@tldr-it-stepankutaj:registry=https://npm.pkg.github.com`.
