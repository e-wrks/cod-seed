"""Exercise the candidate with both earlier suites of synchronous handlers."""
from pathlib import Path
import sys

suite=sys.argv[2]
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/suite))
import check

check.v.tools['trial']=check.v.work/'candidate/build/bin/cod-booter'
if suite=='handler-order':
    check.check(check.jobs('trial'))
else:
    assert suite=='cap-handler'
    check.verify(check.clients('trial'))
