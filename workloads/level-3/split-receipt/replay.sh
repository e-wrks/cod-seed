#!/bin/bash
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared private directory}")
cd "$here/../../.."
export JOBS=${JOBS:-5}
python3 -B "$here/controls.py" "$w"
python3 -B "$here/check.py" "$w"
python3 -B "$here/layouts.py" "$w"
python3 -B "$here/observe_receipts.py" "$w"
# The previous active comparison covered a different action argument shape.
python3 -B - "$w" "$here/../two-formals" <<'PY'
import sys
sys.path.insert(0,sys.argv[2])
import compare
compare.verify('two formals',compare.admitted())
compare.verify('two formals diagnostics',compare.negative())
PY
size -A "$w"/{base,final}/build/driver.o | grep -E 'driver\.o|^\.text '
sha256sum --quiet -c "$w/preserve"
wc -l "$w/preserve"
