#!/bin/bash
# Two separate private comparisons. No changes to the installed prefix.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
level=$(dirname "$here")
w=$(realpath "${1:?empty scratch directory}")
cd "$level/../.."
mkdir "$w/trial"
git archive 1259b0c55853a4838c57dacbc60ad5883f509dd4 booter | tar -xC "$w/trial"
patch -s --batch --fuzz=0 -d "$w/trial" -p1 < "$here/explicit.patch"
bash "$level/mixed-owners/build.sh" "$PWD" "$w/trial" "$PWD/build/bin/cod-seed"
bash "$here/inferred.sh" "$w"
mkdir "$w/fixed"
cp -a "$w/base/booter" "$w/fixed/"
patch -s --batch --fuzz=0 -d "$w/fixed" -p1 < "$here/inferred.patch"
bash "$level/mixed-owners/build.sh" "$PWD" "$w/fixed" "$w/base/build/bin/cod-seed"
