#!/usr/bin/env python3
"""Bundled Alternative[Parsing]. Run with either regular CoD booter."""
from pathlib import Path
from tempfile import TemporaryDirectory

from check import check, edit, moved, read


def projections(home):
    cold = read('Cold.cod')
    check(home, 'Cold', cold, [19])
    check(home, 'Repeat', edit(cold, 'cached <|> fresh', 'cached <|> cached'), [19])
    check(home, 'NoChoice', edit(cold, '    action saved = cached <|> fresh\n', ''), [19])
    escape = edit(cold.split('test();')[0], 'test() -> void',
                  'test(value:const Tree in H) -> ref const Tree in H ∀[const owner H]')
    check(home, 'Escape', edit(escape, 'behave @print(19)', 'return saved()'),
          errors=('possible owner', 'H is allowed'))

    src = read('Projected.cod')
    values = [19, 41, 43, 47, 53] * 2
    check(home, 'Projected', src, values)
    check(home, 'Forward', edit(src, 'compare(red, cached, fresh)', 'compare(red, first, second)'), values)
    exact = edit(src, 'proc compare(', """proc exact(action r:[-> ref const Tree in O] with Parsing in G)
    -> bool ∀[const owner O, const owner G] {
    const ref x = r()
    const ref y = r()
    return sameAtom(x, y)
}

proc compare(""")
    exact = edit(exact, '    const ref x:const Tree in R', '    assert exact(saved)\n    const ref x:const Tree in R')
    check(home, 'Exact', edit(exact, 'a <|> b', 'a <|> a'), values)
    check(home, 'NotExact', exact, errors=('code 5',))
    check(home, 'StillWide', edit(exact, 'action saved = a <|> b',
                                  'action ab = a <|> b\n    action saved = ab <|> ab'), errors=('code 5',))
    check(home, 'PublicOrder', edit(src, 'cached <|> fresh', '(<|>)(fresh -> y, cached -> x)'), values)
    check(home, 'Authority', edit(src, 'slot:Tree in G', 'slot:const Tree in G'),
          errors=('allocation through an owner',))
    check(home, 'Regroup', edit(src, 'cached <|> fresh', '(cached <|> fresh) <|> fresh'), values)
    check(home, 'Write', edit(src, 'red.atom <- 47', 'before.atom <- 47'), errors=('writable place',))
    check(home, 'Outside', edit(src, '        enter(width)\n    }}', '    }}\n    enter(width)'),
          errors=('supply is unproved',))
    check(home, 'NoReject', edit(src, '    effect Parsing::@reject = () => { behave @print(99); return }\n', ''),
          errors=('no installed here symbol',))

    check(home, 'Writable', cold.replace('ref const Tree', 'ref Tree', 1), errors=('code 2',))
    check(home, 'WrongCap', edit(cold, 'region Area', 'cap Other extends Parsing {}\nregion Area')
          .replace('with Parsing', 'with Other', 1), errors=('no selected knowhow',))
    split = edit(cold, '    const ref blue', '    own region r:Area <- make region {}\n    const ref blue')
    split = edit(split, 'blue = make Tree in g', 'blue = make Tree in r')
    check(home, 'WrongReceiverOwner', edit(split, 'in g] with Parsing in g = make pure[ref Tree](blue) in g',
                                          'in r] with Parsing in r = make pure[ref Tree](blue) in r'),
          errors=('actual owner disagrees',))
    check(home, 'WrongTargetOwner', split, errors=(':14:63:', 'actual owner disagrees'))
    twin = edit(cold, 'region Area', 'data Twin { ptr next:Tree, atom:UInt64 }\nregion Area')
    twin = edit(twin, 'blue = make Tree', 'blue = make Twin')
    check(home, 'WrongType', edit(twin, 'fresh:[-> ref const Tree in g] with Parsing in g = make pure[ref Tree]',
                                  'fresh:[-> ref const Twin in g] with Parsing in g = make pure[ref Twin]'),
          errors=('code 2',))

    later = '\nfunc later() -> UInt64 { return false }\n'
    check(home, 'Reuse', edit(src, 'in T =', 'in R =').replace('R is T', 'R is R') + later,
          errors=('Independent calls', 'return expects UInt64, got bool'))
    unguarded = edit(src, 'if (R is T) { return sameAtom(x, y) }\n    return false', 'return sameAtom(x, y)')
    check(home, 'Unguarded', unguarded, errors=('code 5',))
    check(home, 'Singleton', edit(unguarded, 'a <|> b', 'a <|> a'), values)
    check(home, 'WideTwice', edit(unguarded, 'action saved = a <|> b',
                                  'action ab = a <|> b\n    action saved = ab <|> ab'), errors=('code 5',))

    body = src[src.index('    action saved'):src.index('proc enter')]
    triple = edit(src, body, '''    action ab = a <|> b
    action all = ab <|> c
    return all()
}

''')
    triple = edit(triple, 'with Parsing in G)\n    -> bool ∀[const owner A, const owner B, owner G]', '''with Parsing in G,
    action c:[-> ref const Tree in C] with Parsing in G)
    -> [const owner R within (A,B,C)] ref const Tree in R ∀[const owner A, const owner B, const owner C, owner G]''')
    triple = edit(triple, 'assert compare(red, cached, fresh)',
                  'const ref hit = compare(red, cached, fresh, cached)\n    assert hit.atom == 41')
    check(home, 'Three', triple, values)
    for pair in ('A,B', 'B,C', 'A,C'):
        check(home, 'Only' + pair.replace(',', ''), edit(triple, '(A,B,C)', '(' + pair + ')') + later,
              errors=('possible owner', 'return expects UInt64, got bool'))

    scalar = src[:src.index('func sameAtom')] + '''proc enter(width:UInt64) -> void {
    own region g:Area <- make region(width -> ptr_bits) {}
    action cached:[-> UInt64] with Parsing in g = make pure[val UInt64](41:UInt64) in g
    action fresh:[-> UInt64] with Parsing in g = make pure[val UInt64](43:UInt64) in g
    action first = cached <|> fresh
    action second = fresh <|> cached
    behave @print(19)
    effect Parsing::@reject = () => { behave @print(99); return }
    behave @print(first())
    behave @print(second())
}

''' + src[src.index('proc test'):]
    check(home, 'Scalar', scalar, [19, 41, 43] * 2)
    labelled = edit(scalar, '(41:UInt64)', '(41 -> item)')
    labelled = edit(labelled, '    action cached', '    val byte <- 255:UInt8\n    action cached')
    check(home, 'Labelled', edit(labelled, '(43:UInt64)', '(byte -> item)'), [19, 41, 255] * 2)
    marked = edit(labelled, 'proc enter', 'proc once() -> UInt8 { behave @print(7); return 41:UInt8 }\nproc enter')
    check(home, 'PrepareOnce', edit(marked, '41 -> item', 'once() -> item'), [7, 19, 41, 43] * 2)
    check(home, 'WrongLabel', edit(labelled, '41 -> item', '41 -> value'),
          errors=('no parameter with this label',))
    widened = edit(scalar, '(41:UInt64)', '(41:UInt8)')
    check(home, 'Widened', edit(widened, '(43:UInt64)', '(43:UInt8 -> item)'), [19, 41, 43] * 2)
    for n in (41, 0, 2**64 - 1):
        bare = edit(scalar, '(41:UInt64) in g', f'({n}) in g')
        check(home, f'Bare{n}', bare, [19, n, 43] * 2)
    local = edit(scalar, 'region Area', '''data Value { n:UInt64 }
const proc Value.(())() -> UInt64 { return self.n }
region Area''')
    for n in (41, 43):
        local = edit(local, f'make pure[val UInt64]({n}:UInt64) in g', f'make Value in g {{ n <- {n} }}')
    check(home, 'Local', local, [19, 41, 43] * 2)


def branches(home):
    src = read('Choice.cod')
    values = [19, 49, 49, 43, 1, 19, 49, 41, 49, 1, 19, 99, 0, 19, 99, 1, 19, 73, 88, 49, 43, 1] * 2
    moved(home, check(home, 'Choice', src, values), values)
    repeated = edit(src, 'SourceBytes(1, 97)', 'SourceBytes(2, 97)').replace('past <- 1', 'past <- 2')
    repeated = edit(repeated, '(answer <- before.atom):void', '''answer <- before.atom
        action retained = saved
        const ref next = retained()
        assert before is not next''')
    check(home, 'Twice', repeated, ([19, 49, 49, 49, 2] * 2 + values[10:22]) * 2)

    # An ordinary checked exit, independently of the failed cleanup.
    throwing = edit(src, 'using "std:exceptions" UnhandledDeferError', 'using "std:exceptions" Exception')
    throwing = edit(throwing, throwing[throwing.index('array Row'):throwing.index('data Tree')],
                    'data Failed <: Exception { detail:UInt64 }\n')
    throwing = edit(throwing, 'in G ∀[', 'in G throwing Failed ∀[')
    throwing = edit(throwing, '        if (self.fail) { load(1:UInt64):void }\n    }',
                    '    }\n    if (self.fail) { throw Failed { detail <- 73:UInt64 } }')
    throwing = throwing.replace('with Parsing in g', 'with Parsing throwing Failed in g')
    throwing = edit(throwing, 'UnhandledDeferError) { behave @print(73)', 'Failed) { behave @print(bad.detail)')
    check(home, 'Throw', throwing, values)
    unhandled = edit(throwing, throwing[throwing.index('    try {'):throwing.index('    behave @print(answer)')],
                     '    const ref result = saved()\n    answer <- result.atom\n')
    check(home, 'Unhandled', unhandled, errors=('checked exception must be caught',))

    idle = src.split('    action saved')[0] + '}\n'
    check(home, 'Admission', edit(idle, 'region Area', 'cap Empty {}\nregion Area').replace(
        'with Parsing', 'with Empty'), errors=('cap omits a required symbol',))
    direct = edit(src, '    action saved = cached <|> fresh\n', '').replace('before = saved()', 'before = cached()')
    direct = edit(direct, '    test(width, true, false, false, false)\n    test(width, true, true, false, false)\n', '')
    check(home, 'Direct', direct, (values[:5] + values[13:22]) * 2)


with TemporaryDirectory() as scratch:
    home = Path(scratch)
    projections(home)
    branches(home)
