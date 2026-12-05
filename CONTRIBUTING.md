# Contributing to atomium-libs

Native and Node libraries used by [Atomium](https://github.com/tldr-it-stepankutaj/atomium):
`text-buffer`, `git-utils`, `oniguruma`, `superstring`, `spellchecker`, `tree-sitter`, `watcher`, `nsfw`,
`fuzzy-native` (one folder each in `libs/`). General guidelines are in the
[Atomium contributing guide](https://github.com/tldr-it-stepankutaj/atomium/blob/main/CONTRIBUTING.md);
questions go to [Discussions](https://github.com/tldr-it-stepankutaj/atomium/discussions).

## Development

Requirements: Node 24+/26, npm 12, Python 3 and a C++ toolchain (C++20 capable: recent Xcode CLT, GCC 11+,
Visual Studio Build Tools).

```sh
npm install
npm run pack                    # every lib -> dist/<name>-<version>.tgz
node script/build-native.js     # compile the native libs against Electron 45 on this machine
```

Notes:

- The native libs keep their old npm names inside Atomium (`oniguruma`, `text-buffer`, ...) through aliases, because
  third-party packages `require()` them by those names.
- Native addons must be context-aware (`NODE_MODULE_CONTEXT_AWARE`) and, where possible, N-API with `prebuilds/`
  (loaded via `node-gyp-build`). CI builds prebuilds for macOS, Linux and Windows.
- Document every change to vendored upstream code in `PATCHES.md` (and details in `notes/`).
- `npm install` runs with install scripts blocked by npm 12 unless allowed in `allowScripts`.

## Pull requests and releases

1. Make the change, add a line to `CHANGELOG.md` (*Unreleased*) and note it in `PATCHES.md` if it touches vendored code.
2. **Bump `version`** of the affected lib; GitHub Packages refuses to republish an existing version.
3. Push to `main`: `.github/workflows/build-publish.yml` compiles the native libs on three platforms and
   publishes `@tldr-it-stepankutaj/atomium-<name>` to GitHub Packages.
4. Tag a release with `git tag vX.Y.Z && git push --tags` (attaches the tarballs to a GitHub Release).
5. In Atomium and apm bump the aliases (`"git-utils": "npm:@tldr-it-stepankutaj/atomium-git-utils@X.Y.Z"`) and refresh
   their lock files.

## Commit messages and branch rules

### Format

Commit messages and pull request titles follow [Conventional Commits](https://www.conventionalcommits.org/):

```
<type>(<optional scope>): <summary>

<optional body: what and why, wrapped at ~72 characters>

<optional footer: Fixes #123, BREAKING CHANGE: ...>
```

| Type | Use for |
| --- | --- |
| `feat` | a new user-visible feature |
| `fix` | a bug fix |
| `docs` | documentation only |
| `style` | formatting, whitespace (no code change) |
| `refactor` | code change that neither fixes a bug nor adds a feature |
| `perf` | performance improvement |
| `test` | adding or fixing tests |
| `build` | build system, dependencies, packaging |
| `ci` | CI / workflow configuration |
| `chore` | maintenance that fits nowhere else (version bumps, tooling) |
| `revert` | reverting an earlier commit |

Rules: lowercase type, optional scope in parentheses (a package, module or area, e.g. `tree-view`, `install`),
a colon and a space, then a short imperative summary without a trailing period, ideally up to 72 characters.
Mark a breaking change with `!` after the type (`feat(api)!: drop the legacy option`) or a `BREAKING CHANGE:` footer.

Examples:

```
feat(language-json): add json:format command
fix(tree-view): keep selection after rename
docs: describe the release process
build(deps): bump esbuild to 0.25
ci: run commit lint on pull requests
chore: release 1.0.2
```

### How it is checked

- The **Commit lint** workflow runs on every pull request. It checks every commit in the PR and the PR title
  (with squash merging the title becomes the commit on `main`, so it matters most). The rules are in
  `.commitlintrc.json` (the `@commitlint/config-conventional` preset).
- To check locally before you push, enable the bundled hook once: `git config core.hooksPath .githooks`.
- If the check fails, read the message in the workflow log. Fix the title by editing the PR; fix a commit message with
  `git commit --amend` (last commit) or `git rebase -i` (older ones) and `git push --force-with-lease` on your branch.
- Merge commits, reverts and `fixup!`/`squash!` commits created by git are tolerated locally; squash them before merging.

### Branch rules

`main` is protected: changes arrive through pull requests, and force pushes and branch deletion are blocked.
Only the repository owner can bypass this. Keep pull requests small and use the pull request template.

## License

By contributing you agree that your contributions are licensed under the [MIT license](LICENSE.md).
