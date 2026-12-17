#!/bin/bash
# Use a new scratch directory and the existing primary SDK. No installation.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?empty comparison directory}")
ulimit -s 65536
export TMPDIR=$w
bash "$here/../generic-declaration-migration/stage.sh" "$w/stage"
(cd "$w/stage" && ./build.sh)
bash "$here/assemble.sh" "$w/combined"
mkdir "$w/trial"
cp -a "$w/combined"/{booter,seed} "$w/trial/"
patch --batch --fuzz=0 -s -d "$w/trial" -p1 < "$here/compiler.patch"
bash "$here/build.sh" "$w/stage" "$w/combined"
bash "$here/build.sh" "$w/stage" "$w/trial" "$w/combined/build/bin/cod-seed"
