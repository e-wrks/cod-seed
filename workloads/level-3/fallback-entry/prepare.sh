#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?empty private scratch directory}")
cd "$here/../../.."
bash "$here/../cap-invocation/prepare.sh" "$w"
mkdir "$w/candidate"
cp -a "$w/trial/booter" "$w/candidate/"
patch -s --batch --fuzz=0 -d "$w/candidate" -p1 < "$here/compiler.patch"
bash "$here/../mixed-owners/build.sh" "$PWD" "$w/candidate" "$w/base/build/bin/cod-seed"
