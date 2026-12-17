"""Independent finite predictions for #77. No compiler decisions are inputs."""
from collections import Counter
from itertools import combinations, permutations, product

needs = {1: {'AB'}, 3: {'AB', 'A'}, 5: {'AB', 'B'}, 7: {'AB', 'A', 'B'}}


def worlds():
    # Each bit denotes a selected implementation, serial first.
    for a in range(4):
        yield a, a, False, True
    for a, b, direct in product(range(4), range(4), (False, True)):
        yield a, b, direct, False


def select(order, world, collapse=False):
    a, b, direct, equal = world
    available = set()
    if a:
        available.add('A')
    if b:
        available.add('B')
    if direct or (equal and a):
        available.add('AB')
    possible = [m for m in order if needs[m] <= available]
    if collapse and equal:
        return set(possible)
    return {m for m in possible if not any(needs[m] < needs[n] for n in possible)}


def families():
    for size in range(1, 5):
        yield from combinations(needs, size)


def check():
    tally = Counter()
    lost = enlarged = orders = 0
    for world in worlds():
        for family in families():
            best = select(family, world)
            tally[len(best)] += 1
            collapsed = select(family, world, collapse=True)
            if best != collapsed:
                lost += len(best) == 1
                enlarged += len(best) > 1 and collapsed - best == {1}
            for order in permutations(family):
                assert select(order, world) == best
                orders += 1
    print('finite model', dict(tally), 'orders', orders, 'collapsed', lost, enlarged)
    assert (tally, orders, lost, enlarged) == ({0: 280, 1: 236, 2: 24}, 2304, 27, 3)


if __name__ == '__main__':
    check()
