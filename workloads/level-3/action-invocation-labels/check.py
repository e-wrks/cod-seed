"""Verify the declared invocation comparison. Run from the primary checkout."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import permutations
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('compiler', type=Path)
parser.add_argument('--variant', choices=('baseline', 'scope-only', 'trial'), default='trial')
parser.add_argument('--jobs', type=int, default=1)
args = parser.parse_args()
tool = args.compiler.resolve()
here = Path(__file__).resolve().parent
scoped = here.parent / 'scoped-unification'
original = here.parent / 'action-invocation-and-dispatch'
trial = args.variant == 'trial'
modes = ('--check-declarations', '--emit-c-provider', '--run')
needs_label = 'label each explicit argument of an action with multiple invocation binders'
unknown = 'no parameter with this label'
duplicate = 'supplies a parameter more than once'
stale = 'code 6'
cases = []


def run(case):
    name, source, output, error, auxiliary = case
    with tempfile.TemporaryDirectory() as tmp:
        d = Path(tmp)
        for file, contents in auxiliary.items():
            (d / file).write_text(contents)
        path = d / 'Run.cod'
        path.write_text(source)
        dest = d / 'provider'
        dest.mkdir()
        for mode in modes:
            cmd = [tool, mode, path]
            if mode == '--emit-c-provider':
                cmd.append(dest)
            result = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
            if error:
                ok = (0 < result.returncode < 128 and not result.stdout and not list(dest.iterdir())
                      and all(fragment in result.stderr for fragment in error))
            else:
                ok = result.returncode == 0 and ': error:' not in result.stderr
                if mode == '--run':
                    ok = ok and result.stdout.split() == output.split()
                if mode == '--emit-c-provider':
                    ok = ok and all((dest / ('cod_providers.' + extension)).stat().st_size
                                    for extension in ('c', 'h'))
            if not ok:
                raise SystemExit(f'{name} {mode} expected {error or output} got {result.returncode}\n'
                                 f'{result.stdout}{result.stderr}\n{source}')


def sample(name, source, output=None, error=None, **files):
    assert (output is None) != (error is None)
    cases.append((name, source, output, error, files))


def issue(source, text, offset, message):
    start = source.index(text) + offset
    line = source.count('\n', 0, start) + 1
    column = start - source.rfind('\n', 0, start)
    return (f'Run.cod:{line}:{column}: error:', message)


def clause(name, source, call, values, output, bad=None, was=None):
    invocation = call + (' where [' + values + ']' if values is not None else '')
    assert source.count(call) == 1
    program = source.replace(call, invocation)
    if trial and bad:
        actual, message = bad
        sample(name, program, error=issue(program, invocation, invocation.rindex(actual), message))
    elif not trial and was:
        sample(name, program, error=issue(program, invocation, 0, was))
    else:
        sample(name, program, output)


def third():
    original_text = (scoped / 'Third.cod').read_text()
    src = original_text.replace(' where [s2 -> S,p2 -> P,n2 -> N]', '')
    src = src.replace('&& second.past == 1', '&& second.first == 0 && second.past == 1')
    src = src.replace('    assert end.first', '    assert parsing.session.state.offset == 2 && p2.session.state.offset == 1;\n    assert end.first')
    clause('third inferred', src, 'read(two)', None, '43')
    clause('partial N', src, 'read(two)', 'n2 -> N', '43')
    if not trial:
        sample('third original', original_text, '43')
    else:
        for order in permutations(('s2 -> S', 'p2 -> P', 'n2 -> N')):
            clause(str(order), src, 'read(two)', ','.join(order), '43')
        sample('loans after P', (scoped / 'After.cod').read_text(), '43')
    for values, actual, message, old in (
        ('s2,p2,n2', 's2', needs_label, None),
        ('s2', 's2', needs_label, None),
        ('n2', 'n2', needs_label, stale),
        ('s2 -> S,p2,n2 -> N', 'p2', needs_label, None),
        ('n2 -> N,s2', 's2', needs_label, 'code 2'),
        ('s2 -> S,p2 -> G', 'G', unknown, 'code 9'),
        ('n2 -> N,n2 -> N', 'N', duplicate, 'code 9'),
        ('arena -> N', 'arena', stale, stale)):
        clause(values, src, 'read(two)', values, '43', (actual, message), old)


def roots():
    src = (here / 'Roots.cod').read_text()
    sample('named back', src, '41')
    basic = src.replace(' where [b -> L,a -> R]', '')
    for order in (None, 'b -> L', 'a -> R', 'a -> R,b -> L'):
        clause(str(order), basic, 'inspect(back)', order, '41')
    for values, actual, message, old in (
        ('b,a', 'b', needs_label, None),
        ('b', 'b', needs_label, None),
        ('b,a -> R', 'b', needs_label, None),
        ('b -> L,a', 'a', needs_label, None),
        ('a -> R,b', 'b', needs_label, 'code 2'),
        ('b -> L,b -> L', 'L', duplicate, 'code 9'),
        ('a -> L', 'a', stale, stale),
        ('b -> U', 'U', unknown, 'code 9'),
        ('b -> V', 'V', unknown, 'code 9'),
        ('b -> Missing', 'Missing', unknown, 'code 9')):
        clause(values, basic, 'inspect(back)', values, '41', (actual, message), old)
    for values in ('a', 'a,a', 'a -> L,a', 'a -> L,a -> R'):
        clause(values, src, 'inspect(together)', values, '41',
               None if values.endswith('-> R') else ('a,a' if values == 'a,a' else 'a', needs_label))
    sample('reordered private binders', src.replace('const owner V,const owner G,const owner U',
                                                    'const owner G,const owner U,const owner V'), '41')
    sample('consistent private permutation', src.replace('Roots[U,V]', 'Roots[V,U]'), '41')
    flipped = src.replace('-> Roots[U,V]', '-> Roots[V,U]').replace(
        'pair.before -> before, pair.after -> after', 'pair.after -> before, pair.before -> after')
    for mismatch in (flipped, src.replace('-> Roots[L,R] where [const owner L,const owner R]]',
                                        '-> Roots[R,L] where [const owner L,const owner R]]')):
        for use in ('', '    view together := roots(x,z);\n    view one := inspect(together);\n'):
            program = mismatch.split('    view together')[0] + use + '    return 41:UInt64\n}\nbehave @print(compare());\n'
            sample('inconsistent dependency', program, error=('code 2',))
    matched = flipped.replace('-> Roots[L,R] where [const owner L,const owner R]]',
                              '-> Roots[R,L] where [const owner L,const owner R]]')
    prefix, calls = matched.split('    view together')
    sample('matched reversal', prefix + '    view together' + calls.replace('.before.', '.TEMP.').replace(
        '.after.', '.before.').replace('.TEMP.', '.after.'), '41')


def control():
    closed = (here / 'Closed.cod').read_text()
    sample('fixed receiver with no invocation owners', closed, '41')
    for values in ('g', 'g -> G'):
        sample('no open binder', closed.replace('return a()', f'return a() where [{values}]'),
               error=('10:23:', 'generic call instantiation'))

    typed = (original / 'invocation/TypedView.cod').read_text()
    sample('direct inferred', typed.replace('read(it)', 'parser(it)'), '41')
    for values in ('g,s,p,n', 'n -> N', 'p -> P,g -> G,s -> S,n -> N'):
        direct = typed.replace('read(it)', f'parser(it) where [{values}]')
        sample('direct profile', direct, error=('36:19:', 'generic call instantiation'))
    shared = typed.replace(
        'in s {', 'in p {').replace('in n {', 'in p {')
    for values in ('p -> N', 'p -> P, p -> N, p -> S'):
        clause('shared named', shared, 'read(it)', values, '41')
    clause('shared positional', shared, 'read(it)', 'p,p,p', '41',
           ('p,p,p', needs_label))
    clause('shared mixed', shared, 'read(it)', 'p -> N,p -> P,p', '41',
           ('p', needs_label), 'code 2')

    # Repeated occurrences count once. The implementation also has one fresh role.
    one = (here / 'Roots.cod').read_text().replace('Roots[U,V]', 'Roots[U,U]').replace(
        'const owner V,const owner G,const owner U', 'const owner G,const owner U')
    one = one.replace('action inspect:[view Roots[L,R] -> Roots[L,R] where [const owner L,const owner R]]',
                      'action inspect:[view Roots[L,L] -> Roots[L,L] where [const owner L]]')
    one = one.split('    view split')[0] + '    return one.before.atom\n}\nbehave @print(compare());\n'
    for values in ('a', 'a -> L'):
        clause('repeated role', one, 'inspect(together)', values, '17')

    src = (here / 'Single.cod').read_text()
    for values in (None, 'scratch', 'scratch -> N'):
        clause('one binder', src, 'a(c)', values, '41')
    clause('outer owner', src, 'a(c)', 'scratch -> G', '41', ('G', unknown), 'code 9')
    clause('wrong owner', src, 'a(c)', 'g -> N', '41', ('g', stale), stale)
    sample('empty', src.replace('a(c)', 'a(c) where []'), error=('source read failed',))
    fees = (scoped / 'Fees.cod').read_text()
    audit = (scoped / 'Audit.cod').read_text()
    for actual in ('red,blue', 'blue -> U,red -> L'):
        sample('ordinary fee', audit.replace('charge(x,z,1:UInt8)', 'charge(x,z,1:UInt8) where [' + actual + ']'),
               '1731 60 3143', **{'Fees.cod': fees})


def fields():
    historical = original / 'invocation'
    sample('historical syntax', (historical / 'Saved.cod').read_text(),
           error=('WholeSig.cod:1:31:', 'source read failed'),
           **{'WholeSig.cod': (historical / 'WholeSig.cod').read_text()})
    src = (here / 'Replaced.cod').read_text()
    sample('concrete saved and fresh', src, '59')
    sample('fresh stale', src.replace('p -> Y', 'p2 -> Y'), error=('code 6',))
    sample('private label', src.replace('p -> Y', 'p -> P'), error=(unknown if trial else 'code 9',))
    sample('wrong placement', src.replace('with Parsing in g = storage.reader;', 'with Parsing in s = storage.reader;', 1),
           error=('38:5:', 'code 5',))
    field = (here / 'Field.cod').read_text()
    slot = (here / 'Slot.cod').read_text()
    for name, source, line, stop in (
        ('field', field, 3, None),
        ('slot', slot, 11, '19:22'),
        ('slot without call', slot.replace('return slot.op(c) where [scratch -> N]', 'return 41:UInt64'), 11, '19:22'),
        ('store', (original / 'limits/Store.cod').read_text(), 25, '37:22'),
        ('stored', (here / 'Stored.cod').read_text(), 26, '38:25')):
        if args.variant != 'scope-only':
            sample(name, source, error=(f'Run.cod:{line}:22:', 'action signatures and receiver call methods'))
        elif stop:
            sample(name, source, error=(f'Run.cod:{stop}:', 'generic call instantiation'))
        else:
            sample(name, source, '')


if args.variant != 'scope-only':
    third()
    roots()
    control()
fields()
with ThreadPoolExecutor(max_workers=args.jobs) as pool:
    list(pool.map(run, cases))
print(args.variant, len(cases), 'cases per command', modes)
