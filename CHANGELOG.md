# Changelog

Release history of the `atomium-libs` repository; each tag publishes the libraries whose version changed.
The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Details of changes to the
vendored upstream code are in [PATCHES.md](PATCHES.md).

## [Unreleased]

### Changed
- `README.md` documents the language ABI range (9-12) that `atomium-tree-sitter` accepts and what that means for grammar packages.

## [1.0.1] - 2026-12-05

### Changed
- All libraries released at 1.0.1: `atomium-fuzzy-native`, `atomium-git-utils`, `atomium-nsfw`,
  `atomium-oniguruma`, `atomium-spellchecker`, `atomium-superstring`, `atomium-text-buffer`,
  `atomium-tree-sitter`, `atomium-watcher`.

### Fixed
- `atomium-tree-sitter`: native grammars are resolved from `app.asar.unpacked` when running from the packaged
  editor (`Invalid language object` for Go/JSON highlighting).

## [1.0.0] - 2026-11-28

Initial release: the abandoned native libraries Atomium depends on, patched to build with current toolchains
(C++20, current V8/Electron APIs, context-aware addons, N-API prebuilds) and published to GitHub Packages as
`@tldr-it-stepankutaj/atomium-<name>`. CI builds them for macOS, Linux and Windows.

[Unreleased]: https://github.com/tldr-it-stepankutaj/atomium-libs/compare/v1.0.1...HEAD
[1.0.1]: https://github.com/tldr-it-stepankutaj/atomium-libs/releases/tag/v1.0.1
[1.0.0]: https://github.com/tldr-it-stepankutaj/atomium-libs/releases/tag/v1.0.0
