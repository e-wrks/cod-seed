#!/bin/bash
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared private directory}")
cd "$here/../../.."
python3 -B "$here/check.py" "$w"
python3 -B "$here/costs.py" "$w"
python3 -B - "$w" "$here/../bind-widening" <<'PY'
import sys
sys.path.insert(0,sys.argv[2])
import check
for run in (check.installed,check.agreement,check.bound):
    check.previous.verify('widths '+run.__name__,run())
PY
testdir=$(mktemp -d "$w/regress.XXXXXXXX")
ln -s "$w/final" "$testdir/trial"
python3 -B - "$testdir" "$here/../bind-passability" <<'PY'
import sys
sys.path.insert(0,sys.argv[2])
import verify
def mixed():
    for tool,name,text,answer in verify.programs():
        # The isolated writable continuation now binds. Its scalar
        # producer still cannot provide a writable target.
        if name=='LoanInput': answer=('20:21',verify.argument)
        yield tool,name,text,answer
verify.verify('mixed clients',mixed())
PY
size -A "$w"/{base,final}/build/driver.o | grep -E 'driver\.o|^\.text '
sha256sum --quiet -c "$w/preserve"
wc -l "$w/preserve"
