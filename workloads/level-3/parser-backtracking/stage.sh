#!/usr/bin/env bash
# Checked legacy reader with a private library. No write through build/lib/cod.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
dest=$(realpath "${1:?pass a fresh private directory}")
mkdir -p "$dest"/{lib,bin}
test ! -e "$dest/lib/cod" && test ! -L "$dest/lib/cod" || exit 1
cp -a booter/library "$dest/lib/cod"
patch --batch --fuzz=0 -s -d "$dest/lib/cod/pcl" -p1 < "$here/pcl.diff"
ln -s "$PWD"/build/lib/*.a "$dest/lib/"
ln -s "$PWD/.deps/llvm/bin/clang" "$dest/bin/"
cp "${2:-build/checked/bin/cod-booter}" "$dest/bin/cod-booter"
