#!/bin/bash
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared private directory}")
cd "$here/../../.."
python3 -B "$here/check.py" "$w"
python3 -B "$here/observe_caps.py" "$w"
# Repeat the genuine abstract-type clients on the new compiler.
python3 -B - "$w" "$here/../bind-loan" <<'PY'
import sys
sys.path.insert(0,sys.argv[2])
import check
check.verify('abstract loan',check.staged())
check.verify('abstract loan agreement',check.agreement())
PY
python3 -B - "$w" "$here/../bind-widening" <<'PY'
import sys
sys.path.insert(0,sys.argv[2])
import check
check.previous.verify('abstract widths',check.bound())
check.previous.verify('abstract width agreement',check.agreement())
PY
size -A "$w"/{base,final}/build/driver.o | grep -E 'driver\.o|^\.text '
sha256sum --quiet -c "$w/preserve"
wc -l "$w/preserve"
