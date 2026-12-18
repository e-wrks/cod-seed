#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared private scratch directory}")
cd "$here/../../.."
python3 -B "$here/check.py" "$w"
python3 -B "$here/costs.py" "$w"
python3 -B "$here/previous.py" "$w" selector
python3 -B "$here/previous.py" "$w" admission
python3 -B "$here/previous.py" "$w" rebinding
sha256sum --quiet -c "$w/preserve"
