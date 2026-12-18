"""Run the earlier named selector, cap admission and two-layer rebind cases."""
from pathlib import Path
import sys
from runpy import run_path

level=Path(__file__).resolve().parent.parent
suite=sys.argv[2]
tool=Path(sys.argv[1]).resolve()/'final/build/bin/cod-booter'
if suite=='selector':
    sys.path.insert(0,str(level/'nested-caps'))
    import catalog
    catalog.v.tools['develop']=tool
    run_path(str(level/'nested-caps/check.py'),run_name='__main__')
elif suite=='admission':
    sys.path.insert(0,str(level/'cap-invocation'))
    import check
    from clients import basic,propagation,identity
    check.v.tools['trial']=tool
    check.stops.reproduce(row for row in check.cases() if row[0]=='trial')
    check.v.out=check.v.out/'admission'
    check.stops.reproduce(('trial',*row) for row in [*basic(),*propagation(),*identity()] if row[0]!='Generic')
else:
    assert suite=='rebinding'
    sys.path.insert(0,str(level/'action-rebinding'))
    from clients import independent,observed,limits,additional,stops,v
    v.tools['trial']=tool
    stops.reproduce(('trial',*row) for row in [*independent(),*observed(),*limits(),*additional()])
