"""Observe selection and entries without adding CoD output requirements."""
from concurrent.futures import ThreadPoolExecutor
from os import getenv
from scorers import base, final, rated, ordinary, quiet, receipt, first, one, mark, report, answer, direct
from cases import grow
from observe import link

actual = mark('5226 5519 5621 5820')
visits = [1,10,11,10,11,15,20,20,15,20,20]


def observe(text):
    text = one(text,'region Arena','proc "C" mark(n:UInt64) -> UInt64;\nregion Arena')
    text = one(text,'    own region scratch:', '    mark(10:UInt64):void;\n    own region scratch:')
    text = one(text,'defer { (root.past <- 2:UInt64):void }','defer { (root.past <- 2:UInt64):void; mark(11:UInt64):void }')
    text = one(text,'    return @adjust + self.bias','    mark(20:UInt64):void;\n    return @adjust + self.bias')
    text = one(text,first,'    mark(15:UInt64):void;\n'+first)
    return one(text,receipt,receipt+'    mark(1:UInt64):void;\n')


def links():
    yield base,'Prior',report,answer
    yield final,'Unchanged',report,answer
    yield final,'Silent',quiet(rated),answer
    yield final,'Ordinary',ordinary.replace('where [','∀['),mark('5226 5519 5521 5720')
    yield final,'Rated',rated,actual
    yield final,'Local',direct(rated),actual
    yield final,'Visits',observe(rated),actual,visits
    for bits in (32,64):
        yield final,'Moved'+str(bits),grow(observe(rated),bits),actual,visits,4


def measured(job):
    return job[1],link(*job)


if __name__=='__main__':
    with ThreadPoolExecutor(int(getenv('JOBS','4'))) as pool:
        costs = dict(pool.map(measured,links()))
    assert costs['Unchanged']==costs['Prior']
    assert costs['Rated'][1]==costs['Unchanged'][1]
