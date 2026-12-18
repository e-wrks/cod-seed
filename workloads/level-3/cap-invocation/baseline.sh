#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
level=$(dirname "$here")
w=$(realpath "${1:?empty scratch directory}")
cd "$level/../.."
bash "$level/nested-forwarding/inferred.sh" "$w"
mkdir "$w/reference"
cp -a "$w/base/booter" "$w/reference/"
for part in nested-forwarding/inferred three-stops/compiler action-rebinding/compiler cap-admission/compiler cap-forwarding/compiler cap-agreement/compiler; do
    patch -s --batch --fuzz=0 -d "$w/reference" -p1 < "$level/$part.patch"
done
mkdir "$w/trial"
cp -a "$w/reference/booter" "$w/trial/"
bash "$level/mixed-owners/build.sh" "$PWD" "$w/reference" "$w/base/build/bin/cod-seed"
