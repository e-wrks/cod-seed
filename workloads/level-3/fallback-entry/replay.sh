#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared private scratch directory}")
python3 -B "$here/check.py" "$w"
python3 -B "$here/costs.py" "$w"
python3 -B "$here/previous.py" "$w" handler-order
python3 -B "$here/previous.py" "$w" cap-handler
