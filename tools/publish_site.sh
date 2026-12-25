#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# The site of a release, to the gh-pages branch (it replaces what is there; the branch holds only the site):
#   tools/publish_site.sh VERSION [--dry-run]
# The package on it is the release's own from GitHub, the one that was built and signed there. --dry-run: a local
# release build instead, and nothing is pushed: app/build/site to look at (python3 -m http.server -d app/build/site).
set -eu
cd "$(dirname "$0")/.."
V=${1:?usage: tools/publish_site.sh VERSION [--dry-run]}
PKG=app/build/morphogen-$V.fwsc
command -v emcc > /dev/null || { [ -f "$HOME/emsdk/emsdk_env.sh" ] && . "$HOME/emsdk/emsdk_env.sh" > /dev/null 2>&1; }
if [ "${2:-}" = --dry-run ]; then
    ./build.sh --release "$V"
else
    git diff --quiet HEAD || { echo "publish_site.sh: uncommitted changes"; exit 1; }
    [ "$(git rev-parse "v$V^{commit}")" = "$(git rev-parse HEAD)" ] || { echo "publish_site.sh: check out v$V first"; exit 1; }
    gh release download "v$V" --pattern "morphogen-$V.fwsc" --dir app/build --clobber
fi
./build.sh --web --release "$V"
python3 tools/site.py "$PKG" "$V" app/build/site
[ "${2:-}" = --dry-run ] && exit 0
REMOTE=$(git remote get-url origin)
SHA=$(git rev-parse --short HEAD)
NAME=$(git config user.name) MAIL=$(git config user.email)
cd app/build/site
rm -rf .git
git init -q -b gh-pages
git add -A
git -c user.name="$NAME" -c user.email="$MAIL" commit -q -m "Site for MORPHOGEN $V (from $SHA)"
git push -q -f "$REMOTE" gh-pages
rm -rf .git
echo "pushed the site for $V to gh-pages"
