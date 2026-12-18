"""Compare uninstrumented objects, then observe separate clients with native calls."""
from concurrent.futures import ThreadPoolExecutor
from os import getenv
from cases import (bp, link, plain, local, report, explicit, second, grow, mark, shared,
                   restricted, direct_answer, answer, silent, selection, alternate_owner)

tool = bp.work/'final/build/bin/cod-booter'
same = '5213 5512 5527 5722 5618 5813'
different = '5213 5512 6527 6722 5618 5813'
start = [1,10,11,10,11]
normal = [15,20,20]
other = [15,21,21]


def clients():
    yield 'Plain',plain,direct_answer
    yield 'Local',local(report),answer
    yield 'Exact',report,answer
    yield 'Explicit',explicit(report),answer
    yield 'SameEntry',second(report),same
    yield 'Different',second(report,True),different
    yield 'OtherG',alternate_owner(report),same
    idle = report[:report.index(selection)]+selection+'\n    behave @print(7:UInt64)\n}\nexercise();\n'
    yield 'Cold',mark(idle),'7',[1]
    yield 'Visits',mark(report),answer,start+normal*2
    yield 'NoOutput',silent(mark(report)),'',start+normal*2
    yield 'Selection',mark(second(report,True)),different,start+normal+other+normal
    yield 'DirectRepeated',shared(restricted(mark(local(report)))),answer,start+[20]*4
    for bits in (32,64):
        yield f'Moved{bits}',grow(report,bits),answer,(),4
        yield f'Reselected{bits}',grow(mark(second(report,True)),bits),different,start+normal+other+normal,4


def observe(item):
    return item[0],link(tool,*item)


if __name__=='__main__':
    with ThreadPoolExecutor(int(getenv('JOBS','4'))) as pool:
        results = dict(pool.map(observe,clients()))
    assert results['Exact']==results['Explicit']
    counts = {key:sum(counts.values()) for key,(counts,_) in results.items()}
    assert counts['Local'] + 1 == counts['Exact'] == counts['SameEntry'] == counts['OtherG']
    assert counts['Different'] == counts['Exact'] + 1
    assert results['Local'][1] == results['Exact'][1]
    print('links',len(results),'procedure counts',counts)
