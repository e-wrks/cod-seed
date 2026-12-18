"""Finite #77 observations. No compiler input depends on this model."""
from itertools import product
from typing import NamedTuple


class Outcome(NamedTuple):
    visits: str
    state: str
    cursor: int
    offset: int
    expected: frozenset


def leaf(tag, state):
    # e empty rejection, c committed, a attempted, z zero, s consumed zero, t throw.
    return Outcome(tag, state, int(state in 'cs'), int(state in 'cas'),
                   frozenset(tag if state in 'eca' else ''))


def choose(first, second, mutation=''):
    if first.state not in 'ea' and (mutation not in ('t', 'c', 'zs') or first.state not in mutation):
        return first
    hints = second.expected
    if (second.state == 'z' and (first.offset == second.cursor or mutation == 'ignore')
            and mutation != 'drop'):
        hints |= first.expected
    if second.state == 'e':
        hints |= first.expected
    return second._replace(visits=first.visits + second.visits, expected=hints)


def hide(answer):
    return answer._replace(expected=frozenset()) if answer.state == 'z' else answer


def observe(answer):
    if answer.state in 'zs':
        return answer.visits, 0, answer.cursor, answer.cursor, answer.expected | {'y'}
    if answer.state == 't':
        return answer.visits, answer.visits[-1], answer.cursor, None, frozenset()
    return answer.visits, None, answer.cursor, answer.offset, answer.expected


def scan(leaves):
    seen = ''
    misses = set()
    for result in leaves:
        seen += result.visits
        if result.state == 'e':
            misses.update(result.expected)
            continue
        if result.state == 'z':
            return seen, 0, 0, 0, misses | {'y'}
        if result.state == 's':
            return seen, 0, 1, 1, {'y'}
        if result.state == 'c':
            return seen, None, 1, 1, result.expected
        return seen, seen[-1], 0, None, set()
    return seen, None, 0, 0, misses


def grouped(leaves, left, scope='', mutation=''):
    x, w, last = leaves
    if left:
        return choose(choose(x, w, mutation), last, mutation)
    inner = choose(w, last, mutation)
    answer = choose(x, hide(inner) if scope == 'inner' else inner, mutation)
    return hide(answer) if scope == 'whole' else answer


def check():
    # Mutation strings are independent retry sets. "drop" and "ignore"
    # only affect hints, so keep them out of the retry policy.
    changes = dict.fromkeys(['drop', 't', 'c', 'zs'], 0)
    for states in product('eczst', repeat=3):
        leaves = [leaf(*args) for args in zip('xwq', states)]
        for left in (False, True):
            expected = scan(leaves)
            assert observe(grouped(leaves, left)) == expected
            for name in changes:
                changes[name] += observe(grouped(leaves, left, mutation=name)) != expected
    assert list(changes.values()) == [12, 60, 60, 120], changes
    different = 0
    for first, last, scope in product('eca', 'zs', ('', 'inner', 'whole')):
        leaves = leaf('x', first), leaf('w', 'e'), leaf('q', last)
        outcome = observe(grouped(leaves, False, scope))
        different += outcome != observe(grouped(leaves, False, scope, 'ignore'))
    assert different == 2, different
    print('Finite comparison, 250 traces', changes, 'offset differences', different, 'of 18')
