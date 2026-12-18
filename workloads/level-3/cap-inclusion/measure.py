"""Link actual client objects. Observe receiver entries independently of print."""
from concurrent.futures import ThreadPoolExecutor
from os import getenv
import sys
from quotes import (level, prepare, base, final, quote, ordinary, output, history, include, trace, idle, one,
                    receipt, other, covered, other_trace)
import observe

observe.prepare = prepare
sys.path.insert(0,str(level/'rated-scorer'))
import entries
import scorers as r
from cases import grow


def monitored(src):
    text = one(src,'region Shop','proc "C" mark(n:UInt64) -> UInt64;\nregion Shop')
    text = one(text,'    behave @out','    mark(20:UInt64):void;\n    behave @out')
    return one(text,receipt,receipt+'    mark(1:UInt64):void;\n')


def programs():
    yield base,'Prior',history(quote),trace
    yield final,'Exact',quote,trace
    yield final,'Ordinary',ordinary,trace
    yield final,'Output',output,'19'
    yield final,'Repeat',include('charge','rate','print','out','charge'),trace
    yield final,'Cold',monitored(idle(quote)),'',[1]
    yield final,'Entries',monitored(quote),trace,[1,20,20,20]
    yield final,'Split',monitored(covered(include('charge','print','rate',src=other(quote)))),other_trace,[1,20,20,20]
    yield base,'ListRated',r.rated,entries.actual
    yield final,'BracedRated',r.literal,entries.actual
    yield final,'EnteredRated',entries.observe(r.literal),entries.actual,entries.visits
    for bits in (32,64):
        yield final,'Moved'+str(bits),grow(entries.observe(r.literal),bits),entries.actual,entries.visits,4


if __name__=='__main__':
    with ThreadPoolExecutor(int(getenv('JOBS','4'))) as pool:
        result = dict(pool.map(entries.measured,programs()))
    assert result['Prior']==result['Exact']==result['Repeat']
    assert result['ListRated']==result['BracedRated']
