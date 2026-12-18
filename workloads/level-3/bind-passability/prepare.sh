#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?empty private scratch directory}")
cd "$here/../../.."
test -d "$w" && test -z "$(ls -A "$w")" || exit 1
bash "$here/baseline.sh" "$w"
mkdir "$w/trial"
cp -a "$w/base/booter" "$w/trial/"
patch -s --batch --fuzz=0 -d "$w/trial" -p1 < "$here/compiler.patch"
bash "$here/../mixed-owners/build.sh" "$PWD" "$w/trial" "$w/base/build/bin/cod-seed"
