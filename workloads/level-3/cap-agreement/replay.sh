#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared scratch directory}")
python3 -B "$here/check.py" "$w"
python3 -B "$here/measure.py" "$w"
python3 -B "$here/forwarding.py" "$w"
python3 -B "$here/admission.py" "$w"
python3 -B "$here/../cap-admission/previous.py" "$w"
python3 -B "$here/../action-rebinding/previous.py" "$w"
python3 -B "$here/../cap-forwarding/intermediate.py" "$w"
