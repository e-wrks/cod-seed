#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared cap-invocation scratch directory}")
python3 -B "$here/check.py" "$w"
python3 -B "$here/measure.py" "$w"
python3 -B "$here/../cap-invocation/check.py" "$w"
