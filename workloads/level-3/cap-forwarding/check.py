"""Check the installed pair, the earlier private booter and the new trial."""
from quotes import v, stops, historical, copies, presentation, rejection, relays, extra, boundaries

stops.reproduce(historical())
for tool in ('reference','trial'):
    stops.reproduce(copies(tool))
for group in (relays,presentation,extra,boundaries,rejection):
    stops.reproduce(('trial',*row) for row in group())

for name,text,(site,message) in rejection():
    if name.startswith('Later'):
        for command in ('--check-declarations','--emit-c-provider'):
            log=(v.out/'trial'/name/command).read_text()
            first=f':{site}: error: {message}'
            last=f':{len(text.splitlines())}:33: error: {v.mismatch}'
            assert log.startswith('8\n') and log.count(': error: ')==2,log
            assert log.index(first)<log.index(last) and 'diagnostic coverage incomplete' in log,log
