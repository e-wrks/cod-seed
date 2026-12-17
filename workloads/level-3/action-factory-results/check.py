"""Native factory checks for the private action result trial."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
tool = Path(sys.argv[1]).resolve()
baseline = sys.argv[2:] == ['--baseline']
assert len(sys.argv) == 2 or baseline
pick = (here / 'Pick.cod').read_text()
roots = (here / 'ChooseRoots.cod').read_text()
published = (here / 'Established.cod').read_text()
nsp = 'owner N, const owner S, owner P'
nps = 'owner N, owner P, const owner S'
order = 'arguments after an out-of-order label'
duplicate = 'supplies a parameter more than once'
unknown = 'no parameter with this label'
mismatch = 'code 6). The actual owner disagrees with the required owner'
limit = 'requires a common prepared entry'
profile = 'action signatures and receiver call methods'
modes = ('--check-declarations', '--emit-c-provider', '--run')
counts = dict.fromkeys(modes, 0)


def check(src, output=None, errors=(), notes=(), later=False, cap=None):
    assert bool(errors) != (output is not None)
    for mode in modes:
        with tempfile.TemporaryDirectory() as temp:
            d = Path(temp)
            path = d / 'Case.cod'
            path.write_text(src)
            dest = d / 'out'
            dest.mkdir()
            cmd = [tool] + (['--max-diagnostics', str(cap)] if cap else []) + [mode, path]
            if mode == '--emit-c-provider':
                cmd.append(dest)
            run = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
            text = run.stderr.replace(str(path) + ':', '')
            found = [line for line in text.splitlines() if ': error:' in line]
            if errors:
                expected = list(errors)
                if later and mode != '--run' and cap != 1:
                    line = src[:src.index('func later()')].count('\n') + 1
                    expected.append(f'{line}:33: error: operand checking failed (code 10)')
                ok = (0 < run.returncode < 128 and not run.stdout and not list(dest.iterdir())
                      and len(found) == len(expected) and all(e in report for e, report in zip(expected, found))
                      and all(n in text for n in notes))
            else:
                ok = run.returncode == 0 and not found and (mode != '--run' or run.stdout.split() == output.split())
                if mode == '--emit-c-provider':
                    ok = ok and all((dest / f'cod_providers.{ext}').stat().st_size for ext in ('h', 'c'))
            if not ok:
                raise SystemExit(f'{mode} expected {errors or output} {notes} got {run.returncode}\n'
                                 f'{run.stdout}{text}\n{src}')
            counts[mode] += 1


def omit(src):
    return re.sub(r'^    -> action.*\n', '', src, count=1, flags=re.M)


def unused(src):
    return re.split(r'proc (?:exercise|compare)\(', src)[0] + 'behave @print(41:UInt64);\n'


def reverse(src):
    return src.replace('return a }\n    return b', 'return b }\n    return a')


def change_result(src, before, after):
    old = next(line for line in src.splitlines() if line.startswith('    -> action'))
    assert before in old
    return src.replace(old, old.replace(before, after), 1)


def other_method(src):
    method = src[src.index('data Parse['):src.index('proc pick(')]
    method = method.replace('data Parse', 'data Alternate').replace('Parse in G', 'Alternate in G')
    return src.replace('proc pick(', method + 'proc pick(').replace('wide = make Parse', 'wide = make Alternate')


def use(src, clause):
    return src.replace('chosen(two) where [n2,s2]', 'chosen(two)' + (f' where [{clause}]' if clause else ''))


def bad_use(src, clause, actual, reason):
    program = use(src, clause)
    line = next(i for i, s in enumerate(program.splitlines(), 1) if 'chosen(two)' in s)
    column = program.splitlines()[line - 1].rindex(actual) + 1
    check(program, errors=(reason,), notes=(f'{line}:{column}: error:',))


def previous():
    for src in (pick, roots, unused(pick), omit(pick), omit(roots), unused(omit(pick)), unused(omit(roots)), published):
        check(src, errors=(profile,))
    print('46ca88a', counts)


def readers():
    for written, actual, exchanged in ((nsp, 's2', 'p2'), (nps, 'p2', 's2')):
        declared = change_result(pick, nsp, written)
        inferred = omit(pick.replace(nsp, written).replace(nps, written))
        for src in (declared, inferred):
            check(unused(src), '41')
            for sequence in (src, reverse(src)):
                result = '6 12' if sequence == src else '12 6'
                for clause in ('', 'n2', f'n2,{actual}', f'n2 -> N,{actual}', 'p2 -> P,n2 -> N,s2 -> S', 'n2 -> N'):
                    check(use(sequence, clause), result)
                bad_use(sequence, 'n2,' + exchanged, exchanged, mismatch)
    bad_use(pick, 's2 -> S,n2', 'n2', order)
    bad_use(pick, 'n2,p2,s2', 'p2', mismatch)
    bad_use(pick, 'n2 -> N,n2 -> N', 'N', duplicate)
    bad_use(pick, 'g -> G', 'G', unknown)
    check(pick.replace('pick(useA,left,right)', 'pick(useA,left,right) where [g]'), '6 12')
    check(use(pick.replace('pick(useA,left,right)', 'pick(useA,left,right) where [g -> G]'), 'p2 -> P'), '6 12')
    check(pick.replace('pick(useA,left,right)', 'pick(useA,right,left)'), '12 6')
    check(pick.replace('    own region s2:', '''    (fast.step <- 2:UInt64):void;
    (wide.step <- 11:UInt64):void;
    own region s2:'''), '7 16')
    print('pick', counts, flush=True)


def dependency_cases():
    second = 'action b:[view Roots[U,V] -> Roots[U,V] where [const owner U,const owner V]]'
    variants = (
        ('L,R', 'L,R', None),
        ('U,V', 'U,V', ('names', 'Input role 1 binds L', 'Input role 1 binds U')),
        ('L,V', 'L,V', ('names', 'Input role 2 binds R', 'Input role 2 binds V')),
        ('L,R', 'R,L', ('positions', 'Invocation position 1 binds L', 'Invocation position 1 binds R')),
        ('R,L', 'L,R', ('names', 'Input role 1 binds L', 'Input role 1 binds R')),
    )
    for mapping, order_names, conflict in variants:
        x, y = order_names.split(',')
        source = roots.replace(second, f'action b:[view Roots[{mapping}] -> Roots[{mapping}] where [const owner {x},const owner {y}]]')
        assert second in roots
        for branch in (source, reverse(source)):
            check(branch, '41 41')
            if conflict:
                check(unused(omit(branch)), errors=('competing invocation ' + conflict[0],), notes=conflict[1:])
            else:
                check(omit(branch).replace(' -> After', ' -> R').replace(' -> Before', ' -> L'), '41 41')
    swapped = roots.replace(second, second.replace('-> Roots[U,V]', '-> Roots[V,U]'))
    for src in (swapped, reverse(swapped)):
        check(unused(src), errors=('depends on a different input owner',),
              notes=('23:5: error:' if src == swapped else '22:17: error:',
                     'Result component 1 requires the input role Before', 'Result component 1 uses the input role After'))
    check(unused(omit(swapped)), errors=('depends on a different input owner',),
          notes=('22:5: error:', 'Result component 1 requires the input role L', 'Result component 1 uses the input role R'))
    check(roots.replace('inspect(together)', 'inspect(together) where [a,a]'), '41 41')
    check(roots.replace('b -> After', 'b -> V'), errors=(unknown,), notes=('40:44: error:',))
    check(published, '41 41')
    check(published.replace('return publish(a) }', 'return b }').replace(
        '    return b\n', '    return publish(a)\n'), '41 41')
    other = published.replace('action b:[view Roots[Before,After] -> Roots[Before,After] where [const owner Before,const owner After]]',
                              'action b:[view Roots[L,R] -> Roots[L,R] where [const owner L,const owner R]]')
    assert other != published
    check(unused(other), errors=('competing invocation names',),
          notes=('24:17: note: Input role 1 binds Before', '25:5: note: Input role 1 binds L'))
    print('chooseRoots', counts, flush=True)


def recovery():
    problem = 'competing invocation positions'
    location = 'before the factory\'s outer where clause'
    later = 'func later() -> UInt64 { return (2:Int64) }\n'
    for src, first, second in ((pick, 'S', 'P'), (reverse(pick), 'P', 'S')):
        notes = (f'30:17: note: Invocation position 2 binds {first}',
                 f'31:5: note: Invocation position 2 binds {second}', location)
        conflict = omit(src)
        check(unused(conflict), errors=(problem,), notes=notes)
        for cap in (1, 2, None):
            check(unused(conflict) + later, errors=(problem,), notes=notes, later=True, cap=cap)
        # The provisional contract must not leak to a later client. In
        # particular neither second owner is grounds for a third finding.
        for clause in ('', 'n2,s2', 'n2,p2', 'n2 -> N'):
            check(use(conflict, clause) + later, errors=(problem,), notes=notes, later=True)
    check(unused(omit(pick)).replace('    return b', '    return a'), '41')
    check(use(pick, 's2 -> S,n2') + later, errors=(order,), notes=('48:46: error:',), later=True)
    print('recovery', counts, flush=True)


def transport():
    check(pick.replace('    return other.offset', '''    view again := chosen(two);
    assert again.root.atom == 71;
    return other.offset'''), '7 19')
    check(pick.replace('action chosen = pick(useA,left,right);', '''action saved = pick(useA,left,right);
    action chosen = pick(false,left,saved);'''), '6 12')
    check(pick.replace('pick(useA,left,right)', 'pick(false,left,pick(useA,left,right))'), '6 12')
    check(pick.replace('pick(useA,left,right)', 'pick(useA,left,left)'), '6 6')
    check(pick.replace('pick(useA,left,right)', 'pick(useA,left,wide)'), errors=('code 2',))
    # Disagree on the actual controller, independently of the contract.
    separate = pick.replace('    const ref wide', '''    own region e:Arena <- make region {};
    const ref wide''').replace('wide = make Parse in g', 'wide = make Parse in e').replace(
        'with Parsing in g = wide', 'with Parsing in e = wide')
    check(separate, errors=(mismatch,), notes=('41:21: error:',))
    # Disagree on the owner, authority or family in the producer alone.
    check(unused(pick.replace('with Parsing in G)', 'with Parsing in E)').replace(
        '    where [const owner G]', '    where [const owner G,const owner E]')),
        errors=(mismatch,), notes=('32:5: error:',))
    check(unused(pick.replace(']] with Parsing in G\n    where [const owner G]',
                              ']] with Parsing in E\n    where [const owner G, const owner E]')),
          errors=('an owner requires an input that selects it',), notes=('30:27: error:',))
    check(unused(pick.replace('type Parsing;', 'type Parsing; type Other;').replace(
        'with Parsing in G)', 'with Other in G)')), errors=('code 2',), notes=('32:5: error:',))
    check(unused(omit(pick.replace(nps, 'owner N, owner P, owner S'))),
          errors=('code 2',), notes=('31:5: error:',))
    check(unused(roots.replace('view Roots[U,V] -> Roots[U,V] where [const owner U,const owner V]',
                               'view Roots[U,U] -> Roots[U,U] where [const owner U]')),
          errors=('code 2',), notes=('23:5: error:',))
    for src in (other_method(pick), omit(other_method(pick.replace(nps, nsp)))):
        check(unused(src), '41')
        check(src.split('    own region s2')[0] + '''    return 41:UInt64
}
behave @print(exercise(true));
behave @print(exercise(false));
''', '41 41')
        line = next(i for i, s in enumerate(src.splitlines(), 1) if 'chosen(two)' in s)
        check(src, errors=(limit,), notes=(f'{line}:19: error:',))
    # Distinct limitation of the expression form without a named selection.
    inline = pick.replace('    action chosen = pick(useA,left,right);\n', '').replace(
        'chosen(two)', 'pick(useA,left,right) where [g] (two)')
    check(inline, errors=(limit,), notes=('47:19: error:',))
    # Change the source, session and destination on an independent call.
    check(pick.replace('    return other.offset', '''    own region s3:Arena <- make region {};
    own region p3:Arena <- make region {};
    own region n3:Arena <- make region {};
    const ref src = make Source in s3 { next = null; token <- 23:UInt64 };
    const ref next = make Cursor in p3 { next = null; offset <- 9:UInt64 };
    const ref newTree = make Tree in n3 { next = null; atom <- 0:UInt64; first <- 0:UInt64; past <- 0:UInt64 };
    view third := context(src,next,newTree);
    view again := chosen(third) where [p3 -> P,s3 -> S,n3 -> N];
    assert again.root.first == 9 && again.root.past == next.offset;
    assert fresh.source.token == 71 && fresh.root.atom == 59;
    assert again.root.atom == 23;
    return other.offset + next.offset'''), '16 28')
    check(pick.replace('pick(useA,left,right)', 'pick(useA,left,right) where [e]').replace(
        '    own region g:Arena', '    own region e:Arena <- make region {};\n    own region g:Arena'),
        errors=(mismatch,), notes=('41:21: error:',))
    print('transport', counts, flush=True)


if __name__ == '__main__':
    if baseline:
        previous()
    else:
        recovery()
        transport()
        readers()
        dependency_cases()
