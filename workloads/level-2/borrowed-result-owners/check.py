#!/usr/bin/env python3
"""Ordinary bounded loan callers. Run once per regular booter."""
from itertools import product
import os
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
DRIVER = Path(sys.argv[1]).resolve()
BUILD = DRIVER.parents[1]
if BUILD.name == 'checked':
    BUILD = BUILD.parent


def read(name):
    return (HERE / name).read_text()


def edit(source, before, after):
    assert source.count(before) == 1, before
    return source.replace(before, after)


def invoke(args, **options):
    return run(args, text=True, capture_output=True, timeout=60, **options)


def check(home, name, source, expected=None, errors=()):
    path = home / (name + '.cod')
    path.write_text(source)
    providers = home / name
    providers.mkdir()
    for mode in ('--check-declarations', '--emit-c-provider', '--run'):
        if mode == '--run' and expected is None and not errors:
            continue
        args = [DRIVER, mode, path]
        if mode == '--emit-c-provider':
            args.append(providers)
        result = invoke(args)
        if errors:
            assert result.returncode in (1, 2, 8) and not result.stdout, (name, mode, result)
            assert not list(providers.iterdir()), name
            for text in errors:
                assert text in result.stderr, (name, mode, text, result.stderr)
        else:
            assert result.returncode == 0 and not result.stderr, (name, mode, result)
            if mode == '--emit-c-provider':
                assert sorted(p.name for p in providers.iterdir()) == ['cod_providers.c', 'cod_providers.h']
            output = ''.join(f'{value}\n' for value in expected) if mode == '--run' else ''
            assert result.stdout == output, (name, mode, result.stdout, output)
    print(name, 'reject' if errors else 'accept')
    return path


def moved(home, source, expected, owners=2):
    obj = home / 'caller.o'
    exe = home / 'caller'
    result = invoke([DRIVER, source, obj])
    assert result.returncode == 0, result.stderr
    result = invoke([BUILD / 'bin/clang', '-DTRACE_MOVES', '-Wl,--wrap=mremap',
                     ROOT / 'workloads/level-3/fixity-expressions/observe_move.c', obj,
                     BUILD / 'lib/libcod-runtime.a', '-o', exe])
    assert result.returncode == 0, result.stderr
    result = invoke([exe])
    assert result.returncode == 0 and result.stderr.splitlines() == ['large move'] * (2 * owners), result
    assert result.stdout == ''.join(f'{value}\n' for value in expected), result
    print('Four observed backing moves, two owners at each width' if owners == 2 else
          f'{2 * owners} observed backing moves, {owners} owners at each width')


def choices(home, prelude):
    lines = [prelude, read('Choices.inc'), 'proc all() -> void {',
             '    own region red:Area <- make region {}',
             '    own region blue:Area <- make region {}']
    for i, owner in enumerate(('red', 'red', 'blue', 'blue')):
        lines.append(f'    const ref tree{i} = make Tree in {owner} {{ next = null; atom <- {41+i}:UInt64 }}')
    expected = []
    for x, y in product(range(4), repeat=2):
        lines.append(f'    view pair{x}{y} := roots(tree{x}, tree{y})')
        for first, second in product((True, False), repeat=2):
            lines.append(f'    observe({str(first).lower()}, {str(second).lower()}, pair{x}{y})')
            a = x if first else y
            b = x if second else y
            kept = a if a // 2 == x // 2 else x
            expected.extend([int(a // 2 == b // 2), int(a == b), int(a == x), int(a == b), 41 + kept])
    check(home, 'Choices', '\n'.join(lines + ['}', 'all();', '']), expected)


def suite(home):
    select = read('Select.cod')
    compare = read('Compare.inc')
    prefer = read('Prefer.inc')
    run_body = read('Run.inc')
    support = run_body.split('proc keep')[0]
    start = 'using symbol "std:io" @print\n' + select
    program = start + compare + prefer + run_body
    expected = [43, 47, 53, 43, 43, 53] * 2
    check(home, 'Select', select)
    moved(home, check(home, 'Both', program, expected), expected)
    cleanup_moves = start + support + read('MoveCleanup.inc')
    after = [42, 54] * 2
    moved(home, check(home, 'MoveCleanup', cleanup_moves, after), after)
    choices(home, start + compare + prefer + support)
    check(home, 'Cleanup', 'using "std:exceptions" UnhandledDeferError\n' +
          start + support + read('Cleanup.inc'), [47, 73])
    custody = start + support + read('Custody.inc')
    check(home, 'Custody', custody, [41])

    guarded = compare[compare.index('    if (N1'):compare.rindex('\n}')]
    for name, body in [
        ('Direct', 'return N1 is N2 && sameAtom(a, b)'),
        ('Early', 'if (N1 is not N2) return false\n    return sameAtom(a, b)'),
        ('Inverted', 'if (N1 is not N2) { return false } else { return sameAtom(a, b) }'),
        ('Alias', 'const ref copy:const Tree in N1 = a\n    assert sameAtom(a, copy)\n' + guarded),
    ]:
        check(home, name, edit(program, guarded, '    ' + body), expected)
    for name, guard in [('Grouped', '(N1 is N2)'), ('Not', '!(N1 is not N2)'),
                        ('BothTrue', 'N1 is N2 && true')]:
        check(home, name, edit(program, 'if (N1 is N2)', f'if ({guard})'), expected)
    check(home, 'WhereOpened', edit(program, 'return sameAtom(a, c)',
          'return sameAtom(a, c) where [N1 -> O]'), expected)
    # When X and Y coincide, N is not Y is false for both selections.
    check(home, 'Complement', edit(program, 'if (N is X)', 'if (N is not Y)'), [43, 47, 53, 43, 43, 43] * 2)
    check(home, 'Reordered', edit(program, 'within (X,Y)', 'within (Y,X,Y)'), expected)
    check(home, 'Explicit', edit(program, 'Left = select(true, pair)',
          'Left = select(true, pair) where [blue -> Y, red -> X]'), expected)
    forwarded = edit(program, 'proc select', 'proc choose')
    relay = edit(select[select.index('proc select'):], 'within (X,Y)', 'within (Y,X)')
    relay = relay.split('    if (useCache)')[0] + '    return choose(useCache, pair)\n}\n'
    forwarded = edit(forwarded, compare, relay + compare)
    check(home, 'Forwarded', forwarded, expected)
    check(home, 'GuardedReuse', edit(program, 'if (N1 is N2) {',
          'if (X is Y) {\n        const ref again:const Tree in N1 = select(second, pair)\n'
          '        assert sameAtom(again, b)\n    }\n    if (N1 is N2) {'), expected)

    # Two independent calls can reuse a name with an exact bound.
    singleton = edit(select, 'within (X,Y)', 'within (X,X)')
    singleton = edit(singleton, 'return pair.after', 'return pair.before')
    second = 'const ref b:const Tree in N2 = select(second, pair)'
    singleton_client = edit(compare, second, second.replace('N2', 'N1'))
    singleton_client = edit(singleton_client, guarded, '    return sameAtom(a, b)')
    check(home, 'Singleton', singleton + singleton_client)

    later = '\nfunc later() -> UInt64 { return false }\n'
    later_error = 'return expects UInt64, got bool'
    check(home, 'Independent', select + edit(compare, 'in N2 =', 'in N1 =').replace('N2', 'N1') + later,
          errors=(':20:31: error:', ':19:31: note:', 'N1 was bound', 'Independent calls', later_error))
    check(home, 'Conflict', select + edit(compare, 'N1 is N2', 'N1 is not N2') + later,
          errors=(':22:35: error:', ':19:31: note:', ':21:9: note:', 'differs from', later_error))
    check(home, 'WrongSource', edit(select, '(X,Y)', '(X)') + later,
          errors=('Y is a possible owner', 'X is allowed', later_error))
    check(home, 'Unrelated', edit(select, '(X,Y)', '(Y)') + later,
          errors=('X is a possible owner', 'Y is allowed', later_error))
    check(home, 'NarrowForward', edit(forwarded, 'within (Y,X)', 'within (X)') + later,
          errors=('Y is a possible owner', 'X is allowed', later_error))
    check(home, 'Escape', edit(program, 'return preferLongLived(false, mixed)', 'return select(false, mixed)') + later,
          errors=('scratch', 'X is allowed', later_error))
    # The implementation can always return X. A client still sees X or Y.
    narrower = edit(select, 'return pair.after', 'return pair.before')
    bad_client = edit(prefer, '    if (N is X) return a\n    return pair.before', '    return a')
    check(home, 'BodyKnowledge', narrower + bad_client + later,
          errors=('Y is a possible owner', 'X is allowed', later_error))
    check(home, 'NoGuard', edit(program, '    if (N is X) return a\n    return pair.before', '    return a') + later,
          errors=('Y is a possible owner', 'X is allowed', later_error))
    for name, body in [('NoTest', 'return sameAtom(a, b)'),
                       ('AfterJoin', 'if (N1 is N2) { assert sameAtom(a,b) }\n    return sameAtom(a,b)')]:
        check(home, name, edit(select + compare, guarded, '    ' + body) + later,
              errors=('code 5', later_error))
    check(home, 'CallerN', edit(program, 'Left = select(true, pair)',
          'Left = select(true, pair) where [red -> N]') + later, errors=('code 9', later_error))
    check(home, 'MismatchedArguments', edit(program, 'Left = select(true, pair)',
          'Left = select(true, pair) where [blue -> X, red -> Y]'), errors=('code 6',))
    check(home, 'Nominal', edit(program, 'region Area',
          'data Twig { ptr next:Twig, atom:UInt64 }\nregion Area').replace('a:const Tree in Left', 'a:const Twig in Left'),
          errors=('code 2',))
    check(home, 'MutableTarget', edit(program, 'a:const Tree in Left', 'a:Tree in Left'), errors=('code 7',))
    check(home, 'Readonly', edit(program, '(x.atom <- 43', '(a.atom <- 43'), errors=('code 7',))
    check(home, 'NoAllocator', edit(program, '    const ref storage =',
          '    const ref bad = make Tree in Left { next = null; atom <- 3:UInt64 }\n    const ref storage ='),
          errors=('allocation access',))
    guard = '    if (R is not red) { return }\n'
    release = '    release(blue)\n'
    for name, replacement in [('Consumed', release), ('TooLate', release + guard)]:
        victim = edit(custody, guard + release, replacement)
        check(home, name, victim, errors=('region custody is unproved',))


if __name__ == '__main__':
    with TemporaryDirectory(dir=os.environ.get('TMPDIR')) as scratch:
        suite(Path(scratch))
