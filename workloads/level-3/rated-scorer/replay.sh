#!/bin/bash
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared private directory}")
cd "$here/../../.."
export JOBS=${JOBS:-5}
for suite in prior verify_rated previous entries; do
    python3 -B "$here/$suite.py" "$w"
done
# The prior bare markers now reject on both drivers. Keep the explicit
# traced contracts, admission checks and uninstrumented controls.
python3 -B - "$w" "$here/../print-ceiling" <<'PY'
import sys
sys.path.insert(0,sys.argv[2])
import traces
traces.h.stops.reproduce(row for row in traces.runs() if row[0]=='after')
PY
size -A "$w"/{base,final}/build/driver.o | grep -E 'driver\.o|^\.text '
sha256sum --quiet -c "$w/preserve"
wc -l "$w/preserve"
