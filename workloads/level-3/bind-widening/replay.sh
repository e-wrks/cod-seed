#!/bin/bash
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared private directory}")
cd "$here/../../.."
python3 -B "$here/check.py" "$w"
python3 -B "$here/costs.py" "$w"
# Reuse the accepted clients on the new driver. The ordinary projection
# reproducer belongs to the deferred relocation review.
testdir=$(mktemp -d "$w/regress.XXXXXXXX")
ln -s "$w/final" "$testdir/trial"
python3 -B - "$testdir" "$here/../bind-passability" <<'PY'
import sys
sys.path.insert(0,sys.argv[2])
import verify
verify.verify('mixed clients',verify.programs())
PY
size -A "$w"/{trial,final}/build/driver.o | grep -E 'driver\.o|^\.text '
sha256sum --quiet -c "$w/preserve"
wc -l "$w/preserve"
