#!/bin/bash
# Assemble the inferred booter at afbe6ad using the earlier private seed.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
level=$(dirname "$here")
w=$(realpath "${1:?empty scratch directory}")
cd "$level/../.."
bash "$level/nested-forwarding/inferred.sh" "$w"
mkdir "$w/reference"
cp -a "$w/base/booter" "$w/reference/"
for part in nested-forwarding/inferred three-stops/compiler; do
    patch -s --batch --fuzz=0 -d "$w/reference" -p1 < "$level/$part.patch"
done
mkdir "$w/trial"
cp -a "$w/reference/booter" "$w/trial/"
bash "$level/mixed-owners/build.sh" "$PWD" "$w/reference" "$w/base/build/bin/cod-seed"
