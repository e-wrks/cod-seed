"""Each client runs in declaration, C provider and hosted modes."""
from clients import v, stops, earlier, basic, propagation, identity, rejected, site

stops.reproduce(earlier())
cases=[*basic(),*propagation(),*identity()]
stops.reproduce(('trial',*row) for row in cases)

# Distinguish admission at the binding from a missing supply at the call.
for name,src,want in cases:
    if isinstance(want,tuple) and want[1]==rejected:
        line=src.splitlines()[int(want[0].split(':')[0])-1]
        cap=line.split(' with ')[1].split()[0]
        related=site(src,'cap '+cap)
        for mode in ('--check-declarations','--emit-c-provider','--run'):
            log=(v.out/'trial'/name/mode).read_text()
            assert log.count(': error: ')==1 and f':{related}: related location' in log,log
