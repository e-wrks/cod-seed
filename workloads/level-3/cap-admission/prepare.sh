#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?empty scratch directory}")
cd "$here/../../.."
bash "$here/baseline.sh" "$w"
patch -s --batch --fuzz=0 -d "$w/trial" -p1 < "$here/compiler.patch"
bash "$here/../mixed-owners/build.sh" "$PWD" "$w/trial" "$w/base/build/bin/cod-seed"
