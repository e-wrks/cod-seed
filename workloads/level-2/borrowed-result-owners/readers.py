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

    pick = outer[outer.index('proc pick'):outer.index('proc compare')]
    collected = """∃[owner set S] proc pick(first:bool,
    action a:[-> [const owner N within S] ref const Tree in N] with Parsing in G,
    action b:[-> [const owner N within S] ref const Tree in N] with Parsing in G)
    -> action[-> [const owner H within S] ref const Tree in H] with Parsing in G
    ∀[const owner G] {
    if (first) { return a }
    return b
}

"""
    wide = edit(guarded, guarded[guarded.index('proc pick'):guarded.index('proc compare')], collected)
    moved(home, check(home, 'Collect', wide, expected), expected)
    check(home, 'Short', edit(wide, '∃', ''), expected)
    check(home, 'Renamed', wide.replace('owner set S', 'owner set Both').replace('within S', 'within Both'), expected)
    apply = 'pick(flag, cached, fresh)'
    check(home, 'ArgumentOrder', wide.replace(apply, 'pick(flag, fresh -> b, cached -> a)'), expected)
    check(home, 'OrdinarySlot', wide.replace(apply, apply + ' where [G]', 1), expected)
    check(home, 'SetLabel', wide.replace(apply, apply + ' where [G -> S]', 1), errors=('S is determined by input readers',))
    check(home, 'UnboundSet', wide.replace('within S', 'within T', 1), errors=('name binding failed',))
    check(home, 'SetAsOwner', wide.replace('in G,', 'in S,', 1), errors=('name binding failed',))
    check(home, 'NoProducer', wide.replace('[const owner N within S] ref const Tree in N',
                                          'ref const Tree in G'), errors=('S needs a direct contribution',))
    fixed = edit(wide, 'action[-> [const owner H within S]', '[const owner H within S] action[->')
    check(home, 'Premature', fixed, errors=('code 5',))
    unchecked = edit(wide, 'if (R is T) { return sameAtom(x, y) }\n    return false', 'return sameAtom(x, y)')
    check(home, 'Whole', unchecked, errors=('code 5',))
    check(home, 'Single', unchecked.replace(apply, 'pick(flag, fresh, fresh)', 1), expected)
    for i, again in enumerate(('pick(true, old, cached)', 'pick(false, fresh, old)')):
        relay = f'action old = {apply}\n    action saved = {again}'
        check(home, f'Relay{i}', wide.replace('action saved = ' + apply, relay), expected)
        check(home, f'WholeRelay{i}', unchecked.replace('action saved = ' + apply, relay), errors=('code 5',))

    loan = """∃[owner set S] proc take(action a:[-> [const owner H within S] ref const Tree in H] with Parsing in G)
    -> [const owner R within S] ref const Tree in R ∀[const owner G] {
    return a()
}

"""
    direct = edit(wide, 'proc compare', loan + 'proc compare').replace('= saved()', '= take(saved)')
    moved(home, check(home, 'Receive', direct, expected), expected)
    check(home, 'Retain', edit(direct, 'return a()', 'const ref selected = a()\n    return selected'), expected)
    check(home, 'ReceiveWhole', edit(direct, 'if (R is T) { return sameAtom(x, y) }\n    return false',
                                     'return sameAtom(x, y)'), errors=('code 5',))
    check(home, 'NoWidening', wide.replace('action a:[-> [const owner N within S] ref const Tree in N]',
                                           'action a:[-> ref const Tree in G]'), errors=('code 5',))

    # Reverse the shared method's returns. Inside compare, A and B are
    # independent even when demo supplies g twice.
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
            args = call if '->' in call else ', '.join('red' if c == 'r' else 'blue' for c in call)
            program += f'    behave @print(score({args}))\n'
        program += '}\ndemo();\n'
        orders = permutations(methods) if len(methods) < 4 else (methods, reversed(methods))
        for i, order in enumerate(orders):
            check(home, name + str(i), prelude + ''.join(order) + program, expected, (error,) if error else ())

    ambiguous = 'one method requires equal owners at inputs'
    compare('Shared', ['OO', 'XY'], ['rr', 'rb'], [1, 2])
    compare('Named', ['OO', 'XY'], ['red -> a, red -> b', 'blue -> b, red -> a',
                                   'red -> b, red -> a', 'red -> a, blue -> b'], [1, 2, 1, 2])
    compare('NamedCross', ['XXY', 'XYY', 'XYZ'],
            ['blue -> c, red -> b, red -> a', 'blue -> b, red -> a, blue -> c'], [1, 2])
    compare('Duplicate', ['OO', 'XX'], [], error='duplicate signature')
    compare('Crossed', ['XXY', 'XYY', 'XYZ'], ['rrb', 'rbb', 'rbr'], [1, 2, 3])
    compare('NoWinner', ['XXY', 'XYY', 'XYZ'], ['rrr'], error=ambiguous)
    compare('Joined', ['XXY', 'XYY', 'XYZ', 'OOO'], ['rrr', 'rrb', 'rbb', 'rbr'], [4, 1, 2, 3])
    compare('NoCount', ['AAAB', 'CDEE'], ['rrrr'], error=ambiguous)


if __name__ == '__main__':
    with TemporaryDirectory() as scratch:
        readers(Path(scratch))
        patterns(Path(scratch))
