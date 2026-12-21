"""Reached path evidence for the fixed owner overloads in Chain.cod."""
from pathlib import Path
from tempfile import TemporaryDirectory

from check import DRIVER, check, edit, invoke, read


def emission(path, diagnostic=None):
    for flags, suffix in [([], '.o'), (['--emit-bc'], '.bc')]:
        out = path.with_suffix(suffix)
        result = invoke([DRIVER, *flags, path, out])
        if diagnostic:
            assert result.returncode in (1, 2, 8) and diagnostic in result.stderr, result
            assert not out.exists()
        else:
            assert not result.returncode and out.stat().st_size, result


def suite(home):
    source = read('Chain.cod')
    shared, separate = [line for line in source.splitlines(keepends=True) if line.startswith('func score(')]
    guard = 'X is Z && Z is Y'
    reached = f'if ({guard}) return score(a,b);'
    expected = [1, 3, 1]
    for name, test in [
            ('Chain', reached),
            ('Direct', 'if (X is Z && Z is Y && X is Y) return score(a,b);'),
            ('Reverse', 'if (Y is Z && Z is X) return score(a,b);'),
            ('Nested', 'if (X is Z) { if (Y is Z) return score(a,b) }'),
            ('Negated', 'if (!(X is not Z || Z is not Y)) return score(a,b);'),
            ('AfterExit', 'if (X is not Z) return 3:UInt64; if (Z is Y) return score(a,b);'),
            ('Common', 'if ((X is Z && Z is Y) || X is Y) return score(a,b);'),
            ('OnlyRight', 'if (X is Z && (X is not Z || Z is Y)) return score(a,b);'),
            ('OnlyLeft', 'if ((X is Z && Z is Y) || false) return score(a,b);'),
            ('Before', 'if ((X is Z || X is Y) && Z is Y) return score(a,b);'),
            ('TwoJoins', 'if ((X is Z || X is Y) && (Y is X || Z is Y) && Z is Y) return score(a,b);'),
            ('Incoming', 'if (X is Z && (X is Y || Z is Y)) return score(a,b);')]:
        body = edit(source, reached, test)
        for order, methods in [('Forward', shared + separate), ('Swapped', separate + shared),
                               ('Only', shared)]:
            path = check(home, name + order, edit(body, shared + separate, methods), expected)
            if name == 'Chain':
                emission(path)

    check(home, 'Labelled', edit(source, 'score(a,b)', 'score(b -> b, a -> a)'), expected)
    check(home, 'EarlyExits', edit(source, reached + '\n    return 3:UInt64',
          'if (X is not Z) return 3:UInt64; if (Z is not Y) return 3:UInt64; return score(a,b)'), expected)
    check(home, 'ReachedRight', edit(source, reached,
          f'if ({guard} && score(a,b) == 1:UInt64) return 1:UInt64;'), expected)
    check(home, 'BeforeProof', edit(source, reached,
          'if ((X is Z || X is Y) && score(a,b) == 2:UInt64 && Z is Y) return score(a,b);'), expected)
    targets = edit(source, 'return 1:UInt64', 'return b.atom')
    check(home, 'Targets', targets, [41, 3, 43])
    check(home, 'SingleTarget', edit(targets, separate, ''), [41, 3, 43])
    check(home, 'ReorderedTargets', edit(targets, 'score(a,b)', 'score(b -> b, a -> a)'), [41, 3, 43])
    check(home, 'IndependentTargets', edit(edit(source, 'return 2:UInt64', 'return b.atom'),
          guard, 'X is Z'), [41, 41, 43])
    check(home, 'Distinct', edit(source, 'return 1:UInt64',
          'return if (a is b) { 1:UInt64 } else { 0:UInt64 }'), [1, 3, 0])
    check(home, 'Readonly', edit(source, reached,
          f'if ({guard}) {{ (a.atom <- 9:UInt64):void; return score(a,b) }}'), errors=('code 7',))

    longer = edit(source, 'middle:const Tree in Z,',
                  'c:const Tree in C, d:const Tree in D, e:const Tree in E, middle:const Tree in Z,')
    longer = edit(longer, 'const owner Z]', 'const owner C, const owner D, const owner E, const owner Z]')
    longer = edit(longer, guard, 'X is C && E is Z && D is C && Z is Y && D is E')
    check(home, 'Longer', longer.replace('relay(red,', 'relay(red, red, red, red,'), expected)

    # The first and last calls actually have one owner. That fact is not
    # available to relay unless its reached tests establish it.
    for name, body in [
            ('NoProof', 'return score(a,b)'),
            ('Either', 'if (X is Y || X is Z) return score(a,b); return 3:UInt64'),
            ('Joined', f'if ({guard}) {{ assert score(a,b) == 1:UInt64 }}; return score(a,b)'),
            ('OneEdge', 'if (X is Z) return score(a,b); return 3:UInt64')]:
        case = edit(source, reached + '\n    return 3:UInt64', body)
        check(home, name, case, [2, 2, 2])
        bad = check(home, name + 'Only', edit(case, separate, ''), errors=('code 5',))
        emission(bad, 'code 5')

    # The evidence for a difference must still identify the test proving it.
    compare = read('Select.cod') + read('Compare.inc')
    check(home, 'Bound', edit(compare, 'N1 is N2', 'N1 is X && X is N2'))
    check(home, 'Conflict', edit(compare, 'N1 is N2', 'N1 is X && N2 is not X'),
          errors=('differs from', 'N1 was bound', ':21:20: note:'))


if __name__ == '__main__':
    with TemporaryDirectory() as scratch:
        suite(Path(scratch))
