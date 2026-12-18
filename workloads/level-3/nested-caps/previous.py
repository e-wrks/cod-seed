"""Retain the earlier cap and handler clients under the new compiler."""
from pathlib import Path
import sys

level=Path(__file__).resolve().parent.parent
group=sys.argv[2]
sys.path.insert(0,str(level/group))
import check

v=check.v
v.tools['trial']=v.work/'develop/build/bin/cod-booter'
if group=='cap-invocation':
    check.stops.reproduce(row for row in check.cases() if row[0]=='trial')
    from runpy import run_path
    run_path(str(level/group/"previous.py"))
else:
    assert group=='fallback-entry'
    v.tools['candidate']=v.tools['trial']
    check.stops.reproduce(('candidate',*row) for row in check.programs('candidate'))
