"""Compare historical cap clients. Keep previously stopped invocations on both builds."""
from orders import v, one, stops
import offers as a
import quotes as q
import clients as c


def invoked(name,text,site):
    yield 'reference',name,text,(site,v.limit)
    yield 'trial',name,text,None
    # Cover the new immediate call independently of the later bill.
    early='    effect @factor <- 6:UInt64;\n'
    covered=one(text,'    own region g:',early+'    own region g:')
    yield 'trial',name+'Covered',covered,[150,1190,750] if name=='InvokeUnknown' else a.standard


def agreement():
    for job in a.historical():
        if job[0]=='reference' and job[1] in ('Draft','Direct','Unused'):
            yield *job[:3],([] if job[1]=='Unused' else a.standard)
        else:
            yield job
    for group in (a.matrix(a.source),a.timing(a.source),a.right_side(),a.additional(),a.boundaries()):
        for name,text,want in group:
            if name=='InvokeLimit':
                yield from invoked(name,text,'32:5')
            else:
                yield 'trial',name,text,want
    for name,text,want in a.conflicts():
        yield 'trial',name,text,want
        yield 'trial',name+'Later',text+a.later,want


def forwarding():
    for tool,name,text,want in [*q.historical(),*q.copies('reference'),*q.copies('trial')]:
        if tool=='reference':
            if name=='Generic': want=q.expected
            if name=='Unmarked': want=('31:26',v.wrong)
            if name.startswith('Copy') and isinstance(want,tuple): want=q.expected
        yield tool,name,text,want
    for cases in (q.relays,q.presentation,q.extra,q.boundaries,q.rejection):
        for name,text,want in cases():
            if name=='InvokeUnknown':
                yield from invoked(name,text,'21:5')
                continue
            if name=='AbstractActual':
                yield 'reference',name,text,q.expected
                want=q.expected
            if name in ('ExplicitOther','LaterOther','DistinctActual'):
                want=(want[0],a.cap_error)
            yield 'trial',name,text,want


def admission():
    for tool,label,text,want in c.earlier():
        if tool=='reference' and label=='Sample':
            want=[230,1150]
        yield tool,label,text,want
    for name,text,want in [*c.basic(),*c.propagation(),*c.identity()]:
        if name=='Generic':
            yield 'reference',name,text,('17:12',v.limit)
            want=[230,1150]
        yield 'trial',name,text,want


# Each suite owns its client directory and may reuse a historical case name.
for group in (agreement,forwarding,admission):
    v.out=v.out/group.__name__
    stops.reproduce(group())
    if group==agreement:
        for name,src,(site,reason) in a.conflicts():
            for mode in ('--check-declarations','--emit-c-provider'):
                log=(v.out/'trial'/(name+'Later')/mode).read_text()
                first=f':{site}: error: {reason}'
                last=f':{len((src+a.later).splitlines())}:33: error: {v.mismatch}'
                assert log.startswith('8\n') and log.count(': error: ')==2,log
                assert log.index(first)<log.index(last) and 'diagnostic coverage incomplete' in log,log
    v.out=v.out.parent
