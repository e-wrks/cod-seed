#!/bin/bash
# Run in one private lane with the existing SDK and installed 1259b0c objects.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
mixed=$here/../mixed-owners
w=$(realpath "${1:?empty private directory}")
cd "$here/../../.."
bash "$mixed/assemble.sh" "$w/base"
bash "$mixed/build.sh" "$PWD" "$w/base"
mkdir "$w/trial"
cp -a "$w/base/booter" "$w/trial/"
patch -s --batch --fuzz=0 -d "$w/trial" -p1 < "$here/compiler.patch"
bash "$mixed/build.sh" "$PWD" "$w/trial" "$w/base/build/bin/cod-seed"
