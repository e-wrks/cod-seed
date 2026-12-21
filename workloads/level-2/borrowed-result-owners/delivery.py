#!/usr/bin/env python3
"""A saved parser, two independent Store arguments, two live deliveries."""
from pathlib import Path
from tempfile import TemporaryDirectory

from check import check, edit, moved, read


def placements(home):
    cold = read('Cold.cod')
    check(home, 'Together', cold, [19])
    outside = edit(cold, '    const ref red', '    own region h:Area <- make region {}\n    const ref red')
    outside = edit(outside, 'blue = make Tree in g', 'blue = make Tree in h')
    outside = edit(outside, 'in g] with Parsing in g = make pure[ref Tree](blue)',
                   'in h] with Parsing in g = make pure[ref Tree](blue)')
    check(home, 'ForeignField', outside, errors=(':14:63:', 'code 6'))
    split = edit(outside, 'in g = make pure[ref Tree](blue) in g', 'in h = make pure[ref Tree](blue) in h')
    check(home, 'SplitGraph', split, errors=(':15:20:', 'code 6'))


def successes(home, src):
    # Two successful deliveries followed by exhausted choice, cut and failed cleanup.
    tail = [11, 11, 11, 99, 99, 73, 11, 88]
    both = ([1, 2, 17, 21, 98, 98, 61, 67, 1, 2, 45, 49] + tail) * 2
    path = check(home, 'Delivery', src, both)
    moved(home, path, both, owners=4)
    grouped = edit(src, 'cached <|> fresh', '((cached)) <|> (fresh)')
    moved(home, check(home, 'GroupedReaders', grouped, both), both, owners=4)

    # Move all four backings before invoking the same graph again.
    begin = src.index('        const ref x = make Growth')
    end = src.index('        red.first <- 61')
    between = edit(src[:begin] + src[end:], '    cache.miss <- true', src[begin:end] + '    cache.miss <- true')
    between = between.split('    test(width, true, false, false)')[0] + '}\ncases(32);\ncases(64);\n'
    success = both[:15] * 2
    moved(home, check(home, 'Between', between, success), success, owners=4)

    stable = edit(src, 'ref current:Tree', 'const ref current:Tree')
    for role in 'LR':
        stable = edit(stable, f'        {role}.current = {role}.spare\n', '')
    stable = edit(edit(stable, 'left.current.first == 3', 'left.current.first == 1'),
                  'right.current.first == 4', 'right.current.first == 2')
    check(home, 'FixedSlotWriteThrough', stable, both)

    labels = edit(src, 'where [X,Y]', 'where [Y -> R, X -> L]')
    renamed = edit(labels, 'in R ∀[region L:Store, region R:Store]] with Parsing in g',
                   'in V ∀[region U:Store, region V:Store]] with Parsing in g')
    check(home, 'Labels', renamed, both)

    # Reverse the store mapping on every invocation. The cleanup belongs
    # to the enclosing relay and still writes 17 to red and 21 to blue.
    swap = edit(src, 'where [X,Y]', 'where [X -> R, Y -> L]')
    swap = swap.replace('same(first.root, red)', 'same(first.root, blue)')
    swap = swap.replace('same(second.root, blue)', 'same(second.root, red)')
    swap = edit(swap, 'assert left.current.first == 3', 'assert right.current.first == 4')
    swap = edit(swap, 'assert right.current.first == 4\n        behave', 'assert left.current.first == 3\n        behave')
    swap = edit(swap, 'assert first.root.past == 17', 'assert first.root.past == 21')
    check(home, 'Reversed', swap, ([2, 1, 21, 17, 98, 98, 67, 61, 2, 1, 49, 45] + tail) * 2)

    # Switch only the second call. The right arm now sees the redirected
    # left root. Its earlier target and the first receipt stay live.
    spare = src.replace('same(second.root, blue)', 'same(second.root, left.spare)')
    spare = edit(spare, 'assert right.current.first == 4', 'assert right.current.first == 2')
    switched = edit(spare, 'view second := relay(src.text, src.lines, red, blue, saved)',
                    'view second := relay(src.text, src.lines, blue, red, saved)')
    check(home, 'Resupply', switched, ([1, 3, 21, 11, 98, 98, 61, 3, 1, 3, 45, 11] + tail) * 2)
    one = edit(spare, 'where [X,Y]', 'where [X,X]').replace('within (X,Y)', 'within (X)')
    check(home, 'OneActual', one, ([1, 3, 17, 11, 98, 98, 61, 3, 1, 3, 45, 11] + tail) * 2)

    cancel = edit(src, '        if (self.fail) { load(1:UInt64):void }\n', '')
    cancel = edit(cancel, '    const ref t = read() where [X,Y]', """    const ref t = read() where [X,Y]
    defer { if (t.first == 2) { load(1:UInt64):void } }""")
    check(home, 'CancelPrepared', cancel, [73, 11, 88, 99, 99, 73, 11, 88] * 2)

    # A checked departure by the first reader bypasses its viable sibling.
    # Only this explicit catch translates either departure to rejection.
    throwing = edit(src, 'using "std:exceptions" UnhandledDeferError',
                    'using "std:exceptions" { Exception, UnhandledDeferError }')
    throwing = edit(throwing, throwing[throwing.index('array Row'):throwing.index('region Store')],
                    'data Failed <: Exception { detail:UInt64 }\n\n')
    throwing = throwing.replace('∀[const owner G, region L:', 'throwing Failed ∀[const owner G, region L:')
    throwing = throwing.replace('with Parsing in', 'with Parsing throwing Failed in')
    throwing = edit(throwing, 'if (self.commit) { cut() }', 'if (self.commit) { throw Failed { detail <- 71:UInt64 } }')
    throwing = edit(throwing, '        if (self.fail) { load(1:UInt64):void }\n    }',
                    '    }\n    if (self.fail) { throw Failed { detail <- 73:UInt64 } }')
    throwing = edit(throwing, 'behave @print(73)', 'behave @print(22)')
    check(home, 'Unhandled', throwing, errors=('checked exception must be caught',))
    caught = edit(throwing, '    const ref t =', '    try {\n        const ref t =')
    caught = edit(caught, '    return { bytes', '        return { bytes')
    caught = edit(caught, 't.past -> past }', 't.past -> past }\n    } catch (bad:const Failed) { behave @print(bad.detail); behave Parsing::@reject() }')
    check(home, 'Handled', caught, (both[:16] + [71, 99, 73, 99]) * 2)

    compare = edit(src, 'func same(', '''func sameOwner(a:const Tree in G, b:const Tree in G) -> bool ∀[const owner G] { return a is b }
func same(''')
    copy = edit(compare, '        assert second.past', '        assert sameOwner(first.root, first.root)\n        assert second.past')
    check(home, 'SameReceipt', copy, both)
    for name, other in [('Independent', 'second.root'), ('AssumeLeft', 'red')]:
        check(home, name, edit(copy, 'first.root, first.root', 'first.root, ' + other), errors=('code 5',))


def contracts(home, src):
    for keep, missing in ('XY', 'YX'):
        # Fail in the relay even though the parser has the full bound.
        parser, relay = src.split('proc relay')
        narrow = parser + 'proc relay' + edit(relay, 'within (X,Y)', f'within ({keep})')
        check(home, 'Drop' + missing, narrow, errors=(f'region {missing}:Store is a possible owner',
                                                    f'region {keep}:Store is allowed'))
    check(home, 'FirstOnly', src.replace('within (L,R)', 'within (L)'), errors=('code 5',))
    check(home, 'WrongReturn', edit(src, 'return R.current', 'return L.current'), errors=('code 5',))
    check(home, 'WrongArm', edit(src, 'action fresh:[-> ref const Tree in R', 'action fresh:[-> ref const Tree in L'),
          errors=('code 2',))
    for name, clause, code in [('Absent', '', 9), ('Missing', ' where [X]', 9),
                               ('Duplicate', ' where [X -> L, Y -> L]', 9),
                               ('BadLabel', ' where [X -> G,Y -> R]', 9), ('Source', ' where [X,B]', 5)]:
        check(home, name, edit(src, ' where [X,Y]', clause), errors=(f'code {code}',))
    structural = ('structural owner binding',)
    other = edit(src, 'region Store', 'region Other { ref current:Tree, ref different:Tree }\nregion Store')
    other = edit(other, 'spare = make Tree { next = null; first <- 4', 'different = make Tree { next = null; first <- 4')
    check(home, 'DifferentStore', edit(other, 'region right:Store', 'region right:Other'), errors=structural)
    check(home, 'Unbound', src.split('data Cached')[0] +
          'proc bad() -> ref const Tree in X ∀[region X:Store] { return X.current }\n', errors=structural)
    check(home, 'ReadonlyMarker', src.replace('red:Tree in X', 'red:const Tree in X'), errors=structural)
    check(home, 'FixedSlot', edit(src, 'ref current:Tree', 'const ref current:Tree'), errors=('writable place',))
    check(home, 'ReadonlyTarget', edit(src, 'ref current:Tree', 'ref current:const Tree'), errors=('writable place',))
    check(home, 'WriteLoan', edit(src, 'red.first <- 61', 'first.root.first <- 61'), errors=('writable place',))
    check(home, 'NoReject', edit(src, '    effect Parsing::@reject = () => { behave @print(99); return }\n', ''),
          errors=('Parsing::@reject',))
    outside = edit(src, '    during(bytes, lines, p.session, p.issue) {\n        return parse(bytes, red, blue, saved)\n    }',
                   '    return parse(bytes, red, blue, saved)')
    check(home, 'NoSession', outside, errors=('Parsing::@active',))
    escape = edit(src, '    return { bytes -> source, t -> root,', '''    own region local:Area <- make region {}
    const ref extra = make Tree in local { next = null; first <- 5; past <- 7 }
    return { bytes -> source, extra -> root,''')
    check(home, 'Escape', escape, errors=('own region local', 'region X:Store is allowed'))


with TemporaryDirectory() as directory:
    work = Path(directory)
    delivery = read('Delivery.cod')
    placements(work)
    successes(work, delivery)
    contracts(work, delivery)
