#!/bin/bash
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared private directory}")
cd "$here/../../.."
python3 -B "$here/compare.py" "$w"
python3 -B "$here/visits.py" "$w"
# The old baseline used an earlier compiler. Reuse the accepted native
# tests against this implementation without changing that historical pin.
python3 -B - "$w" "$here/../bind-cap" <<'PY'
import sys
sys.path.insert(0,sys.argv[2])
import check
check.verify('earlier width, loan and fee',check.principal())
check.verify('identity and selection',check.identity())
jobs=list(check.admissions())
for job in jobs:
    check.check_fee(*job)
print('cap diagnostics',len(jobs),'sources',len(jobs)*3,'commands, all rejected',flush=True)
PY
size -A "$w"/{base,final}/build/driver.o | grep -E 'driver\.o|^\.text '
sha256sum --quiet -c "$w/preserve"
wc -l "$w/preserve"
