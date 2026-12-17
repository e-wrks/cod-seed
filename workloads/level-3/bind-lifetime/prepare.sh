#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
work=$(realpath "${1:?new scratch directory}")
cd "$here/../../.."
# Reproduce the reviewed private baseline including its provider comparison.
bash "$here/../paired-results/prepare.sh" "$work"
mkdir "$work/trial"
cp -a "$work/base/booter" "$work/trial/"
patch --fuzz=0 --batch -s -p1 -d "$work/trial" < "$here/compiler.patch"
bash "$here/../mixed-owners/build.sh" "$PWD" "$work/trial" "$work/base/build/bin/cod-seed"
