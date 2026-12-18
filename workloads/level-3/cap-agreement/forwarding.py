"""Keep earlier cap forwarding inputs intact, updating only changed expectations."""
from offers import quotes as q, v, stops, cap_error


def regression():
    for tool,name,text,want in [*q.historical(),*q.copies('reference'),*q.copies('trial')]:
        if tool=='reference':
            if name=='Generic': want=q.expected
            if name=='Unmarked': want=('31:26',v.wrong)
            if name.startswith('Copy') and isinstance(want,tuple): want=q.expected
        yield tool,name,text,want
    for cases in (q.relays,q.presentation,q.extra,q.boundaries,q.rejection):
        for name,text,want in cases():
            if name=='AbstractActual':
                yield 'reference',name,text,want
                want=q.expected
            if name in ('ExplicitOther','LaterOther','DistinctActual'):
                want=(want[0],cap_error)
            yield 'trial',name,text,want


stops.reproduce(regression())

# A failed concrete cap substitution now has the same recovery behavior
# as a failed inner application.
for tool,label,text,want in regression():
    if label.startswith('Later') and tool=='trial':
        for command in ('--check-declarations','--emit-c-provider'):
            log=(v.out/tool/label/command).read_text()
            assert log.startswith('8\n') and 'diagnostic coverage incomplete' in log,log
            assert f':{len(text.splitlines())}:33: error: {v.mismatch}' in log,log
