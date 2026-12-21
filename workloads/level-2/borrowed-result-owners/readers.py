#!/usr/bin/env python3
"""Readers and owner equality for fixed methods, run once per checked stage."""
from itertools import permutations
from pathlib import Path
from tempfile import TemporaryDirectory

from check import check, edit, moved, read


def readers(home):
    outer = read('Reader.cod')
    expected = [41, 47, 43, 53] * 2
    moved(home, check(home, 'Outer', outer, expected), expected)
    inner = edit(outer, '[const owner H within (A,B)] action[-> ',
                 'action[-> [const owner H within (A,B)] ')
    check(home, 'Fresh', inner, errors=('code 5',))
    singleton = edit(inner, 'pick(flag, cached, fresh)\n    const ref x',
                     'pick(flag, cached, cached)\n    const ref x')
    check(home, 'Collapsed', singleton, expected)
    guarded = inner.replace('ref x =', 'ref x:const Tree in R =').replace('ref y =', 'ref y:const Tree in T =')
    guarded = edit(guarded, 'return sameAtom(x, y)', 'if (R is T) { return sameAtom(x, y) }\n    return false')
    check(home, 'Guarded', guarded, expected)
    check(home, 'Different', edit(guarded, 'R is T', 'R is not T'), errors=('code 5',))
    check(home, 'Reused', edit(guarded, 'in T =', 'in R =').replace('R is T', 'R is R'), errors=('code 5',))
    check(home, 'NotInBound', edit(outer, 'within (A,B)', 'within (A)'), errors=('code 5',))
    check(home, 'WrongRole', edit(outer, '[const owner H within (A,B)] action[-> ref const Tree in H]',
                                   'action[-> ref const Tree in A]'), errors=('code 5',))
    check(home, 'WrongCap', edit(outer, 'cap Parsing {}','cap Parsing {}\ncap Other {}').replace(
        'in g] with Parsing in g =', 'in g] with Other in g ='), errors=('code 2',))
    check(home, 'Where', outer.replace('pick(flag, cached, fresh)', 'pick(flag, cached, fresh) where [A,B,G]', 1),
          expected)

    # Reverse the shared method's two returns so the selection is observable.
    # Inside compare, A and B are independent even when demo supplies g twice.
    pick = outer[outer.index('proc pick'):outer.index('proc compare')]
    shared = pick.replace('[const owner H within (A,B)] ', '').replace('in H]', 'in O]')
    shared = shared.replace('in A]', 'in O]').replace('in B]', 'in O]')
    shared = shared.replace('const owner A, const owner B, ', 'const owner O, ')
    shared = edit(shared, '{ return a }\n    return b', '{ return b }\n    return a')
    for name, methods in [('First', shared + pick), ('Second', pick + shared)]:
        program = edit(outer, pick, methods)
        program = edit(program, 'return sameAtom(x, y)', 'behave @print(x.atom)\n    return sameAtom(x, y)')
        check(home, name, program, [41, 43, 53, 43, 41, 47] * 2)


def method(pattern, marker):
    params = ', '.join(f'{arg}:const Tree in {owner}' for arg, owner in zip('abcd', pattern))
    owners = ', '.join('const owner ' + owner for owner in dict.fromkeys(pattern))
    return f'func score({params}) -> UInt64 ∀[{owners}] {{ return {marker}:UInt64 }}\n'


def patterns(home):
    fixture = read('Reader.cod')
    prelude = 'using symbol "std:io" @print\n' + fixture[fixture.index('data Tree'):fixture.index('array Growth')]

    def compare(name, patterns, calls, expected=(), error=None):
        methods = [method(p, n + 1) for n, p in enumerate(patterns)]
        program = '''proc demo() -> void {
    own region g:Area <- make region {}
    own region h:Area <- make region {}
    const ref red = make Tree in g { next = null; atom <- 41:UInt64 }
    const ref blue = make Tree in h { next = null; atom <- 41:UInt64 }
'''
        for call in calls:
            args = ', '.join('red' if c == 'r' else 'blue' for c in call)
            program += f'    behave @print(score({args}))\n'
        program += '}\ndemo();\n'
        orders = permutations(methods) if len(methods) < 4 else (methods, reversed(methods))
        for i, order in enumerate(orders):
            check(home, name + str(i), prelude + ''.join(order) + program, expected, (error,) if error else ())

    ambiguous = 'ambiguous ordinary method selection'
    compare('Shared', ['OO', 'XY'], ['rr', 'rb'], [1, 2])
    compare('Duplicate', ['OO', 'XX'], [], error='duplicate signature')
    compare('Crossed', ['XXY', 'XYY', 'XYZ'], ['rrb', 'rbb', 'rbr'], [1, 2, 3])
    compare('NoWinner', ['XXY', 'XYY', 'XYZ'], ['rrr'], error=ambiguous)
    compare('Joined', ['XXY', 'XYY', 'XYZ', 'OOO'], ['rrr', 'rrb', 'rbb', 'rbr'], [4, 1, 2, 3])
    compare('NoCount', ['AAAB', 'CDEE'], ['rrrr'], error=ambiguous)


if __name__ == '__main__':
    with TemporaryDirectory() as scratch:
        readers(Path(scratch))
        patterns(Path(scratch))
