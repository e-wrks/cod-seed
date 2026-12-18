#!/bin/bash
# Reuse the b669a29 action-intermediate harness with this trial as its fixed build.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?scratch directory}")
root=$(mktemp -d "$w/intermediate.XXXXXXXX")
ln -s "$w/base" "$root/base"
ln -s "$w/trial" "$root/fixed"
python3 -B "$here/../nested-forwarding/previous.py" "$root"
