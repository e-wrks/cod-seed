#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared private scratch directory}")
cd "$here/../../.."
python3 -B "$here/check.py" "$w"
python3 -B "$here/costs.py" "$w"
python3 -B "$here/previous.py" "$w" cap-invocation
python3 -B "$here/previous.py" "$w" fallback-entry
sha256sum --quiet -c "$w/preserve"
