"""Link real objects. Markers do not participate in the uninstrumented cost comparison."""
from concurrent.futures import ThreadPoolExecutor
from os import getenv

from controls import combined
from inputs import (bp, link, direct, scorer, nominal, answer, unused, pair, trace, grow, mutate)


def jobs():
    yield 'Direct',direct,answer,(),0
    yield 'Receiver',nominal,answer,(),0
    yield 'Cap',scorer,answer,(),0
    yield 'Bias',mutate(scorer),'5212 5512 5618',(),0
    yield 'Uncalled',trace(unused(scorer)),'7',[1],0
    yield 'Single',trace(scorer),answer,[1,10,11,20,20,20],0
    for first in (False, True):
        client = pair(scorer,first)
        key = 'SharedFirst' if first else 'SplitFirst'
        yield key,client,combined,(),0
        yield key+'Trace',trace(client),combined,[1,10,11,20,10,11,20,20,20,20,20],0
        for bits in (32,64):
            yield key+str(bits),grow(client,bits,'gsnt'),combined,(),4
    for owner in 'gsn':
        yield 'Move'+owner,grow(scorer,32,owner),answer,(),1


def execute(case):
    name, *args = case
    return name, link(bp.work/'final/build/bin/cod-booter',name,*args)


if __name__ == '__main__':
    with ThreadPoolExecutor(int(getenv('JOBS','4'))) as pool:
        results = dict(pool.map(execute,jobs()))
    assert results['Receiver'] == results['Cap']
    print(len(results),'links. Same private procedures and requests with the abstract parent or cap.')
