#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared cap-invocation scratch directory}")
python3 -B "$here/check.py" "$w"
python3 -B "$here/costs.py" "$w"
bash "$here/../cap-reentry/replay.sh" "$w"
python3 -B "$here/../cap-invocation/previous.py" "$w"
