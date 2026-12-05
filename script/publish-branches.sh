#!/bin/sh
# Publishes every libs/<dir> as its own branch `lib-<dir>` (the folder becomes the branch root),
# so that npm can install it straight from git:
#   "oniguruma": "git+https://github.com/tldr-it-stepankutaj/atomium-libs.git#lib-oniguruma"
# npm cannot install a sub-folder of a repository, hence one branch per library.
# Usage: script/publish-branches.sh [dir ...]   (run from a clean, committed checkout; needs push access)
set -e
cd "$(dirname "$0")/.."
dirs="$*"; [ -n "$dirs" ] || dirs=$(ls libs)
for d in $dirs; do
  git subtree split --prefix="libs/$d" -b "lib-$d" >/dev/null
  git push -f origin "lib-$d"
  git branch -D "lib-$d" >/dev/null
  echo "published lib-$d"
done
