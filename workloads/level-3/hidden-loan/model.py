"""Finite reference, with separate caches even in a shared store."""
from itertools import product

pairs = tuple(product((True,False),repeat=4))


def compare(shared,pair,after=41):
    stores = [[41,41]] if shared else [[41],[41]]
    def select(left,hit):
        side = int(not left)
        owner = 0 if shared else side
        cells = stores[owner]
        if hit:
            return owner,side if shared else 0
        cells.append(after)
        return owner,len(cells)-1
    a = select(*pair[:2])
    again = a
    b = select(*pair[2:])
    stores = [store.copy() for store in stores]
    stores[0][0] = 53
    stores[-1][int(shared)] = 59
    def read(target):
        return stores[target[0]][target[1]]
    common = a[0]==b[0]
    values = read(a),read(b)
    trace = (int(common),int(a==again),int(a==b),int(common and values[0]==values[1]),*values)
    shortcuts = (
        (pair[0]==pair[2])!=common,
        (pair[:2]==pair[2:])!=(a==b),
        (a[1]==b[1])!=(a==b),
        values!=tuple(53 if left else 59 for left in pair[::2]),
        values!=(41,41))
    return trace,shortcuts


def check():
    observations = [compare(shared,p) for shared in (True,False) for p in pairs]
    counts = tuple(map(sum,zip(*(v[:4] for v,_ in observations))))
    wrong = tuple(map(sum,zip(*(errors for _,errors in observations))))
    assert counts==(24,32,4,10) and wrong==(8,4,4,24,24), (counts,wrong)
    print('owners, aliases, targets, guarded equalities',counts,'shortcut differences',wrong)
