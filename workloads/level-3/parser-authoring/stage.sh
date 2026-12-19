#!/bin/bash
# Assemble the same private library for the short review and the full checks.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
level=$(dirname "$here")
build=$(realpath "${1:?private build}")
tmp=$(realpath "${2:?fresh stage}")
lib=$tmp/lib/cod
tool=$tmp/bin/cod-booter
test ! -e "$lib" && test ! -L "$lib" || exit 1
mkdir -p "$tmp/bin" "$tmp/lib"
ln -s "$build/booter" "$tmp/booter"
cp "$build/build/bin/cod-booter" "$tool"
ln -s "$build/build/bin/clang" "$tmp/bin/"
ln -s "$build/build/lib/"*.a "$tmp/lib/"
cp -a "$build/booter/library" "$lib"
cp "$level/private-profile/guarded/monad/__modu__.cod" "$lib/monad/Core.cod"
cp "$level/private-profile/guarded/pcl/Alternative.cod" "$lib/pcl/"
cp "$here"/pcl/*.cod "$lib/pcl/"
cp "$here"/monad/*.cod "$lib/monad/"
patch --batch --fuzz=0 -s -p1 -d "$lib" < "$here/passage.diff"
patch --batch --fuzz=0 -s -p1 -d "$lib/pcl" < "$here/byte-count.diff"
patch --batch --fuzz=0 -s -p1 -d "$lib/pcl" < "$level/operator-declarations/missing/pcl.diff"
