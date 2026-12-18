#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?empty private scratch directory}")
cd "$here/../../.."
bash "$here/../fallback-entry/prepare.sh" "$w"
mkdir "$w/develop"
cp -a "$w/candidate/booter" "$w/develop/"
patch -s --batch --fuzz=0 -d "$w/develop" -p1 < "$here/compiler.patch"
bash "$here/../mixed-owners/build.sh" "$PWD" "$w/develop" "$w/base/build/bin/cod-seed"
