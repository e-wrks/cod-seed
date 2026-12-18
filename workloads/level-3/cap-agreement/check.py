"""Check each receipt or rejection before testing diagnostic recovery."""
from offers import (v, stops, source, matrix, timing, historical, right_side,
                    boundaries, additional, conflicts, later)


def negatives():
    for name,src,want in conflicts():
        yield name,src,want
        yield name+'Later',src+later,want


stops.reproduce(historical())
for cases in (matrix(source),timing(source),right_side(),additional(),boundaries(),negatives()):
    stops.reproduce(('trial',*row) for row in cases)
for name,src,(site,reason) in conflicts():
    for mode in ('--check-declarations','--emit-c-provider'):
        log=(v.out/'trial'/(name+'Later')/mode).read_text()
        first=f':{site}: error: {reason}'
        last=f':{len((src+later).splitlines())}:33: error: {v.mismatch}'
        assert log.startswith('8\n') and log.count(': error: ')==2,log
        assert log.index(first)<log.index(last) and 'diagnostic coverage incomplete' in log,log
