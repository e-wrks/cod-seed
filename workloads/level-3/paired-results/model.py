"""Allowed owner pairs are a finite oracle only. No source or calls are generated."""
from collections import Counter
from itertools import product

contracts = {name: {name} for name in ('XX', 'XY', 'YX', 'YY')}
contracts['shared'] = {'XX', 'YY'}
contracts['independent'] = set(contracts) - {'shared'}


def model():
    costs = Counter()
    independent = false_accepts = lost = 0
    for left, right in product(contracts.values(), repeat=2):
        choices = left | right
        before = {p[0] for p in choices}
        after = {p[1] for p in choices}
        single = all(p[0] == p[1] for p in choices)
        twice = all(a[0] == b[1] for a,b in product(choices, repeat=2))
        independent += twice
        false_accepts += before == after and not single
        lost += single and not all(a == b for a,b in product(before, after))
        if single:
            costs[(left != choices) + (right != choices)] += 1
    assert costs == {0:3, 1:4, 2:2}
    assert (independent, false_accepts, lost) == (2,17,7)
    print('36 choices, within 9, across 2, false accepts 17, lost 7, edits 0/1/2 = 3/4/2')


if __name__ == '__main__':
    model()
