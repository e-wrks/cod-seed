#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?empty private directory}")
cd "$here/../../.."
bash "$here/baseline.sh" "$w"
mkdir "$w/final"
cp -a "$w/base/booter" "$w/final/"
patch -s --batch --fuzz=0 -d "$w/final" -p1 < "$here/compiler.patch"
bash "$here/../mixed-owners/build.sh" "$PWD" "$w/final" "$w/base/build/bin/cod-seed"
