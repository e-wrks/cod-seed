#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
level=$(dirname "$here")
w=$(realpath "${1:?empty scratch directory}")
cd "$level/../.."
bash "$level/nested-forwarding/inferred.sh" "$w"
mkdir "$w/fixed"
cp -a "$w/base/booter" "$w/fixed/"
patch -s --batch --fuzz=0 -d "$w/fixed" -p1 < "$level/nested-forwarding/inferred.patch"
mkdir "$w/trial"
cp -a "$w/fixed/booter" "$w/trial/"
bash "$level/mixed-owners/build.sh" "$PWD" "$w/fixed" "$w/base/build/bin/cod-seed"
