"""Require declaration, provider and hosted agreement for each supported comparison."""
from calls import (v, stops, site, earlier, draft, schedule, no_outer, smaller, extras,
                   trials, two, supporting, canonical, lifetime, diagnostics)

v.tools['candidate']=v.work/'candidate/build/bin/cod-booter'


def programs(profile):
    installed=profile in ('first','checked')
    admit=profile=='candidate'
    src=earlier if installed else draft
    if installed:
        yield 'Draft',draft,('5:5','source read failed (code 25)')
        yield 'WrongSlot',diagnostics(src),('19:69','source read failed (code 20)')
    yield from smaller(admit)
    for label,text,want,safe in trials():
        yield 'Visited'+label,text,want if safe and (admit or label.endswith('Five')) else (site(text,'demo());'),v.need)
    for tail in (False,True):
        for amount in (None,5,8):
            text=two(tail,amount)
            want=[409,900+(amount if tail else 9)] if amount or (admit and not tail) else (site(text,'demo());'),v.need)
            yield f'Two{int(tail)}At{amount}',text,want
    yield from supporting(admit)
    for name,text,matched in canonical():
        want=[905 if name=='TwoSupplied' else 909] if (matched and admit) or name.endswith('Supplied') else (site(text,'demo());'),v.need)
        yield 'Identity'+name,text,want
    yield from lifetime(installed)
    yield from schedule(src)
    yield from no_outer(src,admit)
    yield from extras(src,admit)


if __name__=='__main__':
    for profile in ('first','checked','trial','candidate'):
        stops.reproduce((profile,*row) for row in programs(profile))
