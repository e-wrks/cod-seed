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

    collect_three(home, wide, expected)
    separate_sets(home, wide, expected)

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


def collect_three(home, wide, expected):
    # The body is checked with A, B and C independent. The caller's one g
    # exercises the regional action ABI while keeping all targets live.
    header = wide[wide.index('proc compare'):wide.index('    action saved')]
    header = header.replace('proc compare', 'proc combine').replace(
        ' in B] with Parsing in G)', ' in B] with Parsing in G,\n    action third:[-> ref const Tree in C] with Parsing in G)')
    header = header.replace('const owner B,', 'const owner B, const owner C,')
    header = header.replace('-> bool ∀', '-> action[-> [const owner Z within (A,B,C)] ref const Tree in Z] with Parsing in G ∀')
    body = """    action ab = pick(flag, cached, fresh)
    action saved = pick(true, ab, third)
    return saved
}

"""
    demo = wide[wide.index('proc demo'):].replace('    assert compare(flag, cached, fresh)\n', '')
    demo = demo.replace('action saved = pick(flag, cached, fresh)', 'action saved = combine(flag, cached, fresh, cached)')
    abc = wide[:wide.index('proc compare')] + header + body + demo
    check(home, 'Three', abc, expected)
    last = edit(abc, 'pick(true, ab, third)', 'pick(false, ab, third)')
    last = edit(last, '    action saved = combine(flag, cached, fresh, cached)', '''    const ref gold = make Tree in g { next = null; atom <- 59:UInt64 }
    action third:[-> ref const Tree in g] with Parsing in g = make pure[ref Tree](gold) in g
    action saved = combine(flag, cached, fresh, third)''')
    last = edit(last, '    blue.atom <- 53:UInt64', '    blue.atom <- 53:UInt64\n    gold.atom <- 61:UInt64')
    moved(home, check(home, 'Last', last, [59, 61] * 4), [59, 61] * 4)
    check(home, 'ReversedUnion', edit(abc, '(A,B,C)', '(C,A,B,C)'), expected)
    both = edit(abc, 'action saved = pick(true, ab, third)',
                'action bc = pick(false, fresh, third)\n    action saved = pick(true, ab, bc)')
    check(home, 'Intersect', both, expected)
    for i, program in enumerate((abc, both)):
        check(home, f'NeedThird{i}', edit(program, '(A,B,C)', '(A,B)'), errors=('code 5', 'C is a possible owner'))
        check(home, f'NeedSecond{i}', edit(program, '(A,B,C)', '(A,C)'), errors=('code 5', 'B is a possible owner'))
    later = edit(abc, '(A,B,C)', '(A,B)') + 'proc fail() -> UInt64 { return true }\n'
    check(home, 'MemberAndResult', later, errors=('C is a possible owner', 'Membership in the required bound is unproved',
                                                  'A is allowed', 'B is allowed', 'return expects UInt64'))
    repeat = edit(abc, 'ab, third', 'ab, ab')
    check(home, 'Repeat', edit(repeat, '(A,B,C)', '(A,B)'), expected)
    pair = 'action old = pick(flag, cached, fresh)\n    action saved = pick(true, old, old)'
    independent = wide.replace('action saved = pick(flag, cached, fresh)', pair, 1)
    check(home, 'RepeatOpens', edit(independent, 'if (R is T) { return sameAtom(x, y) }\n    return false',
                                    'return sameAtom(x, y)'), errors=('code 5',))


def separate_sets(home, wide, expected):
    split = edit(wide, 'owner set S]', 'owner set S, owner set U]')
    split = edit(split, 'action b:[-> [const owner N within S]', 'action b:[-> [const owner N within U]')
    check(home, 'SplitTooNarrow', split, errors=('code 5',))
    united = edit(split, 'owner H within S', 'owner H within (S | U)')
    check(home, 'Union', united, expected)
    check(home, 'LabeledUnion', united.replace('pick(flag, cached, fresh)',
                                              'pick(flag, fresh -> b, cached -> a) where [G -> G]', 1), expected)
    check(home, 'UnionRepeat', edit(united, 'S | U', 'U | S | U'), expected)
    check(home, 'NeedLeft', edit(united, 'S | U', 'G | U'), errors=('S is a possible owner',))
    check(home, 'NeedRight', edit(united, 'S | U', 'S | G'), errors=('U is a possible owner',))
    check(home, 'UnionOrder', edit(united, 'S | U', 'U | S'), expected)
    right = edit(split, 'owner H within S', 'owner H within U').replace('    if (first) { return a }\n', '')
    check(home, 'RightOnly', right, [43, 53] * 4)
    check(home, 'RepeatSet', edit(united, 'owner set U', 'owner set S'), errors=('name binding failed',))
    check(home, 'NoPartition', edit(united, 'owner N within U', 'owner N within (S | U)'),
          errors=('U needs a direct contribution',))
    check(home, 'SecondLabel', united.replace('pick(flag, cached, fresh)', 'pick(flag, cached, fresh) where [G -> U]', 1),
          errors=('U is determined by input readers',))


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
    compare('NamedOverlap', ['XXY', 'XYY'], ['red -> c, red -> a, red -> b'], error=ambiguous)
    compare('Duplicate', ['OO', 'XX'], [], error='duplicate signature')
    compare('Crossed', ['XXY', 'XYY', 'XYZ'], ['rrb', 'rbb', 'rbr'], [1, 2, 3])
    compare('NoWinner', ['XXY', 'XYY', 'XYZ'], ['rrr'], error=ambiguous)
    compare('Joined', ['XXY', 'XYY', 'XYZ', 'OOO'], ['rrr', 'rrb', 'rbb', 'rbr'], [4, 1, 2, 3])
    compare('NoCount', ['AAAB', 'CDEE'], ['rrrr'], error=ambiguous)


if __name__ == '__main__':
    with TemporaryDirectory() as scratch:
        readers(Path(scratch))
        patterns(Path(scratch))
