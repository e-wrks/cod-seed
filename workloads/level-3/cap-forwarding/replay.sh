#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
prior="$here/../cap-admission"
w=$(realpath "${1:?prepared scratch directory}")
python3 -B "$here/check.py" "$w"
python3 -B "$here/measure.py" "$w"
python3 -B "$here/admission.py" "$w"
python3 -B "$prior/previous.py" "$w"
python3 -B "$here/../action-rebinding/previous.py" "$w"
# 4ed6c89 already parses cap Pricing in NoHead.
python3 -B "$here/intermediate.py" "$w"
