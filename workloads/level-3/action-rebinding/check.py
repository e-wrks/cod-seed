"""Check original, corrected and counterexample clients in all three modes."""
from clients import historical, layered, independent, observed, limits, additional, stops, v

assert __debug__
stops.reproduce(historical())
stops.reproduce(layered())
stops.reproduce(('trial',*row) for row in [*independent(),*observed(),*limits(),*additional()])

# The two standalone commands recover past the rejected write. Hosting can
# return at the first error. Every stopped provider was checked by v.check.
for name,text,(site,reason) in independent():
    if name.endswith('Later'):
        later=len(text.splitlines())
        for mode in ('--check-declarations','--emit-c-provider'):
            folder=v.out/'trial'/name
            log=(folder/mode).read_text()
            first=f':{site}: error: {reason}'
            second=f':{later}:33: error: {v.mismatch}'
            assert log.startswith('8\n') and log.count(': error: ')==2,log
            assert log.index(first)<log.index(second) and 'diagnostic coverage incomplete' in log,log
print('Three independent return diagnostics recovered in each standalone mode.')
