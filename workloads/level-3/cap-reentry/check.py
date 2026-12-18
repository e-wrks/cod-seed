"""Compare declaration checks, provider output and hosted execution."""
from bundles import (v, stops, schedules, admission, extra, historical, direct_return,
                     accumulator, fixed, amounts, prices, estimate, invoice)


def comparison():
    for name,src,expected,site in [('Estimate',estimate,amounts(),'11:12'),
                                   ('Invoice',invoice,prices(),'10:12')]:
        yield 'reference',name,src,(site,v.limit)
        for profile in ('reference','trial'):
            yield profile,name+'Concrete',fixed(src),expected


def proof():
    yield 'trial','DirectReturn',direct_return(invoice),('33:5','operand checking failed (code 186)')
    yield 'trial','Local',accumulator(invoice),('45:9','operand checking failed (code 7)')
    for rows in (schedules(lambda text:text),admission(False),extra()):
        for row in rows:
            yield 'trial',*row


if __name__=='__main__':
    stops.reproduce(historical())
    stops.reproduce(comparison())
    jobs=list(proof())
    stops.reproduce(jobs)
    for profile,name,src,want in jobs:
        if isinstance(want,tuple) and 'declared cap' in want[1]:
            for mode in ('--check-declarations','--emit-c-provider','--run'):
                report=(v.out/profile/name/mode).read_text()
                assert ':4:1: related location' in report,report
