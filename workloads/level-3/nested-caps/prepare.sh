#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?empty private scratch directory}")
cd "$here/../../.."
# Capture the installation before the first private build. Keep the original
# snapshot if preparation is accidentally repeated in the same directory.
(
    set -o noclobber
    {
        sha256sum build/bin/cod-booter build/bin/cod-seed build/checked/bin/cod-booter \
            build/lib/libcod-llvm.a build/lib/libcod-runtime.a
        find -L build/lib/cod -type f -print0 | LC_ALL=C sort -z | xargs -0 -r sha256sum
    } > "$w/preserve"
)
bash "$here/../fallback-entry/prepare.sh" "$w"
mkdir "$w/develop"
cp -a "$w/candidate/booter" "$w/develop/"
patch -s --batch --fuzz=0 -d "$w/develop" -p1 < "$here/compiler.patch"
bash "$here/../mixed-owners/build.sh" "$PWD" "$w/develop" "$w/base/build/bin/cod-seed"
