#!/usr/bin/env bash
# Copy the regular library for a disposable, caller-specific run.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
dest=$(realpath "${1:?pass a fresh private directory}")
mkdir -p "$dest"/{lib,bin}
test ! -e "$dest/lib/cod" && test ! -L "$dest/lib/cod" || exit 1
cp -a booter/library "$dest/lib/cod"
booter=$(realpath "${2:-build/checked/bin/cod-booter}")
ln -s "$(dirname "$booter")"/../lib/*.a "$dest/lib/"
ln -s "$PWD/.deps/llvm/bin/clang" "$dest/bin/"
cp "$booter" "$dest/bin/cod-booter"
