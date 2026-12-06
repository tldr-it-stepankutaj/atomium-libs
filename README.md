# atomium-libs

[![CI](https://github.com/tldr-it-stepankutaj/atomium-libs/actions/workflows/build-publish.yml/badge.svg)](https://github.com/tldr-it-stepankutaj/atomium-libs/actions/workflows/build-publish.yml)
[![license: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE.md)
[![last commit](https://img.shields.io/github/last-commit/tldr-it-stepankutaj/atomium-libs?color=5B4FE9)](https://github.com/tldr-it-stepankutaj/atomium-libs/commits/main)

Node / native libraries that Atomium depends on and that are not Atomium packages (they are consumed through
`npm install`, not `apm install`). One folder per library in `libs/`:

`atomium-text-buffer`, `atomium-git-utils`, `atomium-oniguruma`, `atomium-superstring`, `atomium-spellchecker`, `atomium-tree-sitter`,
`atomium-watcher` (`@atomium/watcher`), `atomium-nsfw` (`@atomium/nsfw`), `atomium-fuzzy-native` (`@atomium/fuzzy-native`).
Atomium installs them under their old names through npm aliases (`"oniguruma": "npm:@tldr-it-stepankutaj/atomium-oniguruma@1.0.1"`), because
third-party packages `require('oniguruma')`, `require('text-buffer')`, ...

The native ones are the patched copies from `atomium/vendor/*.tgz` (unpacked); see `PATCHES.md` and `notes/`.
The CI (`build-publish.yml`) compiles them for macOS, Linux and Windows; the Linux/Windows builds were fixed after the first CI runs
(see `PATCHES.md`). Prebuilt binaries are checked into the tarballs only for the platforms CI builds.

## Tree-sitter language ABI

`atomium-tree-sitter` is node-tree-sitter 0.17.x with the core library at `TREE_SITTER_LANGUAGE_VERSION` 12: it loads
grammars whose generated parser has language ABI **9 to 12** and rejects newer ones with
`Incompatible language version. Compatible range: 9 - 12`. A grammar package must therefore pin a release that
generates such a parser (check `#define LANGUAGE_VERSION` in its `src/parser.c`); for example `tree-sitter-rust` 0.17.0
(ABI 12) works and 0.24 (ABI 14/15) does not. `tree-sitter-css` 0.19 (ABI 13) is affected too, so CSS falls back to its
TextMate grammar. Upgrading the core would remove the limit but changes the node binding API.

## Build and publish

    npm run pack                    # all libs -> dist/<name>-<version>.tgz
    node script/build-native.js     # compile the native libs against Electron 45 on this machine

`.github/workflows/build-publish.yml`: every push/PR to `main` packs the libs and compiles the native ones on macOS,
Linux and Windows (Linux/Windows may fail, see `PATCHES.md`). Pushing a tag publishes the tarballs as a GitHub Release:

    git tag v1.0.1 && git push --tags

## GitHub Packages (npm)
Every push to `main` also publishes the libraries as `@tldr-it-stepankutaj/atomium-<name>` (e.g. `@tldr-it-stepankutaj/atomium-git-utils`,
`@atomium/watcher` -> `@tldr-it-stepankutaj/atomium-watcher`). Consume them with an npm alias, e.g. in `package.json`:
`"git-utils": "npm:@tldr-it-stepankutaj/atomium-git-utils@1.0.1"` plus `.npmrc`:
`@tldr-it-stepankutaj:registry=https://npm.pkg.github.com`.

## Contributing, changelog, license

See [CONTRIBUTING.md](CONTRIBUTING.md), [CHANGELOG.md](CHANGELOG.md) and [SECURITY.md](SECURITY.md).
Released under the [MIT license](LICENSE.md); upstream authors are kept in each library's `package.json` and license.
Related: [atomium](https://github.com/tldr-it-stepankutaj/atomium), [apm](https://github.com/tldr-it-stepankutaj/apm),
[atomium-packages](https://github.com/tldr-it-stepankutaj/atomium-packages).
