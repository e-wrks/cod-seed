"""Require declaration, provider and hosted agreement on each expectation."""
from catalog import (draft,installed,fixed,v,one,site,stops,local,annotated,earlier,head,direct,isolated,
                     timing,entries,expiry,coverage,extra,later,conflicts,catalog_formal,calls_in_order)


def controls():
    for name,src,want in (('Draft',draft,('5:5','source read failed (code 25)')),
                          ('Annotated',one(installed,local,annotated),('32:5',v.wrong)),
                          ('Earlier',one(installed,'proc order',earlier+'proc order'),('21:17',v.limit))):
        yield name,src,want
    yield from timing(installed)
    yield from expiry(installed)
    for name,src,want in entries(installed):
        if name.endswith('Discard'):
            want=(site(src,'list():void'),'operand checking failed (code 1)')
        yield name,src,want
    for name,src,want in timing(fixed):
        yield 'Fixed'+name,src,want


def baseline():
    yield 'Concrete',catalog_formal(),[238,150]
    yield 'Method',draft.split('proc selectRate')[0],[]
    yield 'Unused',head(draft),('18:17',v.limit)
    yield 'Caller',draft,('18:17',v.limit)
    yield 'Local',direct(draft),('28:5',v.limit)
    yield 'Binding',isolated(draft),('25:5',v.limit)


if __name__=='__main__':
    for profile in ('first','checked'):
        stops.reproduce((profile,*row) for row in controls())
    stops.reproduce(('candidate',*row) for row in baseline())
    rows=[*timing(draft),*entries(draft),*expiry(draft),*coverage(),*extra(),*calls_in_order()]
    for label,src,want in conflicts():
        rows.extend([(label,src,want),(label+'Later',src+later,want)])
    stops.reproduce(('develop',*row) for row in rows)
    for label,src,(location,reason) in conflicts():
        for mode in ('--check-declarations','--emit-c-provider'):
            log=(v.out/'develop'/(label+'Later')/mode).read_text()
            first=f':{location}: error: {reason}'
            last=f':{len((src+later).splitlines())}:33: error: {v.mismatch}'
            assert log.startswith('8\n') and 'diagnostic coverage incomplete' in log,log
            assert log.index(first)<log.index(last) and log.count(': error: ')==(2 if label.endswith('Body') else 3),log
            if not label.endswith('Body'):
                line,col=map(int,location.split(':'))
                assert log.index(first)<log.index(f':{line+2}:{col}: error: {reason}')<log.index(last),log
