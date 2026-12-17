"""Run separately against the supported, combined and corrective private stages."""
import argparse
from collections import Counter
from itertools import product
from pathlib import Path
import subprocess
import tempfile

here = Path(__file__).resolve().parent
old = here.parent / 'action-factory-owners'
p = argparse.ArgumentParser()
p.add_argument('booter', type=Path)
p.add_argument('stage', choices=('supported', 'combined', 'trial'))
args = p.parse_args()
tool = args.booter.resolve()
modes = ['--check-declarations', '--emit-c-provider', '--run']
counts = Counter()
later = 'func later() -> UInt64 { return (2:Int64) }\n'
invoke = (here / 'Invoke.cod').read_text()
forward = (here / 'Forward.cod').read_text()
local_run = (here / 'LocalRun.cod').read_text()
two, local, case = [(old / (name + '.cod')).read_text().replace('where [', '∀[')
                    for name in ['TwoExtra', 'Local', 'Case']]
fixed = 'action input requires a different fixed owner'
fresh = 'action input cannot exchange a fixed owner with a fresh invocation owner'
dependency = 'action result changes a dependency on a fixed owner'
profile = 'generic call instantiation is outside'
result = '19 53 37 47'
small = '41'
concrete = (invoke[:invoke.index('proc adapt')] + invoke[invoke.index('proc compare'):]).replace(
    '    action read = adapt(y,x,inspect);\n', '').replace('read(in', 'inspect(in').replace('d -> L', 'd -> T')
opened = invoke.replace('Triple[L,E,F]', 'Triple[L,M,N]').replace(
    '∀[const owner L]]', '∀[const owner L,const owner N,const owner M]]').replace(
    'Triple[T,e,f]', 'Triple[T,B,C]').replace('∀[const owner T]]', '∀[const owner T,const owner B,const owner C]]')
exchanged = two.replace('-> action[view Triple[L,E,F] -> Triple[L,E,F]', '-> action[view Triple[L,E,F] -> Triple[L,F,E]')


def observe(src, output='', *, errors=(), notes=(), cap=None):
    assert bool(output) != bool(errors)
    for mode in modes:
        with tempfile.TemporaryDirectory() as folder:
            d = Path(folder)
            source = d / 'Test.cod'
            source.write_text(src)
            out = d / 'provider'
            out.mkdir()
            cmd = [tool, mode, source] + ([out] if mode == '--emit-c-provider' else [])
            if cap:
                cmd.extend(['--max-diagnostics', str(cap)])
            proc = subprocess.run(cmd, text=True, capture_output=True, timeout=60)
            text = proc.stderr.replace(str(source) + ':', '')
            actual = [s for s in text.splitlines() if ': error:' in s]
            expected = errors[:1] if mode == '--run' else errors[:cap]
            if expected:
                good = (proc.returncode in (1, 2, 8) and not proc.stdout and not list(out.iterdir())
                        and len(actual) == len(expected) and all(line.startswith(loc + ': error:') and why in line
                            for line, (loc, why) in zip(actual, expected)) and all(note in text for note in notes))
            else:
                good = (proc.returncode == 0 and not actual and
                        proc.stdout.split() == (output.split() if mode == '--run' else []))
                if mode == '--emit-c-provider':
                    good = good and all((out / ('cod_providers.' + ext)).stat().st_size for ext in ['c', 'h'])
            if not good:
                raise SystemExit(f'{cmd} expected {output or expected} {notes}, got {proc.returncode}\n{proc.stdout}{text}\n{src}')
            counts[mode, 'accept' if output else 'reject'] += 1


def reject(src, location, reason, *notes):
    observe(src, errors=[(location, reason)], notes=notes)


def base():
    if args.stage == 'supported':
        for src, loc in [(two,'10:20'), (local,'13:20'), (case,'8:27')]:
            reject(src, loc, 'source read failed (code 20)')
        return
    reject(case, '11:5', fresh)
    observe(opened, result)
    if args.stage == 'combined':
        for src in [two, exchanged]:
            reject(src, '10:5', profile)
        reject(local, '13:5', 'code 2)')
        reject(local_run, '16:5', 'code 2)')
        reject(invoke, '21:5', profile)
        reject(concrete, '31:5', 'code 2)')
        reject(forward, '14:5', fixed, 'requires owner G', 'uses owner G')


def declarations():
    # Change just the promised output. The unread result is still checked.
    prefix, end = two.rsplit('-> Triple[L,E,F]', 1)
    for roles in product('LEFG', repeat=3):
        src = prefix + '-> Triple[' + ','.join(roles) + ']' + end
        if roles == tuple('LEF'):
            observe(src, small)
        else:
            first = next(i for i, r in enumerate(roles) if r != 'LEF'[i])
            reject(src, '13:5', dependency, f'Result component {first+1} requires owner ' + roles[first],
                   f'Result component {first+1} uses owner ' + 'LEF'[first])
    reject(two.replace('Triple[L,E,F]', 'Triple[L,F,E]', 2), '13:5', fixed,
           'Input role 2 requires owner E', 'Input role 2 uses owner F')
    observe(two.replace('Triple[L,E,F]', 'Triple[Z,E,F]', 2).replace('owner L]', 'owner Z]', 1), small)


def forwarding():
    for spelling in ['G', 'Store']:
        helper, caller = forward.split('proc adapt')
        src = helper.replace('G', spelling) + 'proc adapt' + caller
        notes = ['12:8: note: Input role 2 requires owner G', '14:5: note: Input role 2 uses owner E']
        reject(src, '14:5', fixed, *notes)
        observe(src.replace('Roots[Before,G]', 'Roots[Before,E]'), small)
        for limit in [None, 1, 2]:
            observe(src + later, errors=[('14:5', fixed), ('17:33', 'code 10)')], notes=notes, cap=limit)


def partitions(keys):
    if not keys:
        yield ''
        return
    for part in partitions(keys[:-1]):
        for value in dict.fromkeys(part + keys[-1]):
            yield part + value


def calls():
    observe(local, small)
    observe(local_run, small)
    observe(concrete, result)
    # Each tree has its own cell even if two roles name the same store.
    # The second call always uses d. The first ranges over all partitions.
    for _, e, f, a in partitions('gefa'):
        text = invoke.replace('Tree in e {', f'Tree in {e} {{').replace('Tree in f {', f'Tree in {f} {{')
        text = text.replace('Tree in a {', f'Tree in {a} {{').replace('Triple[T,e,f]', f'Triple[T,{e},{f}]')
        observe(text, result)

    start = invoke.index('proc adapt')
    past = invoke.index('proc compare')
    adapt = invoke[start:past]
    permuted = invoke.replace('Triple[U,V,W]', 'Triple[W,U,V]').replace(
        'owner W,const owner G,const owner V,const owner U', 'owner G,const owner U,const owner V,const owner W')
    for text in [invoke, permuted]:
        observe(text.replace('y:const Tree in F,x:const Tree in E', 'x:const Tree in E,y:const Tree in F')
                .replace('adapt(y,x,inspect)', 'adapt(x,y,inspect)'), result)
        observe(text.replace('y:const Tree in F,x:const Tree in E,\n    ', '')
                .replace('Parsing in G)', 'Parsing in G,y:const Tree in F,x:const Tree in E)')
                .replace('adapt(y,x,inspect)', 'adapt(inspect,y,x)'), result)
    helper = adapt.replace('proc adapt', 'proc through').replace('Triple[L,E,F]', 'Triple[Z,X,Y]').replace(
        'const owner L', 'const owner Z').replace('owner E,const owner F', 'owner X,const owner Y').replace(
        'Tree in F,x:const Tree in E', 'Tree in Y,x:const Tree in X')
    observe(invoke[:start] + helper + invoke[start:].replace('return b\n', 'return through(y,x,b)\n'), result)
    observe(invoke.replace('action read = adapt(y,x,inspect);',
                           'action tmp = adapt(y,x,inspect);\n    action read = adapt(y,x,tmp);'), result)
    observe(invoke.replace('action read = adapt(y,x,inspect);',
                           'action saved = inspect;\n    action read = adapt(y,x,saved);'), result)
    observe(invoke.replace('    -> action[view Triple[L,E,F] -> Triple[L,E,F] ∀[const owner L]] with Parsing in G\n', ''), result)
    observe(invoke.replace('read(in2) where [d -> L]', 'read(in2)'), result)
    observe(invoke.replace('∀[', 'forall ['), result)
    reject(invoke.replace('adapt(y,x,inspect)', 'adapt(x,y,inspect)'), '38:19', 'code 6)')
    reject(invoke.replace('Triple[T,e,f]', 'Triple[T,f,e]'), '38:19', 'code 6)')
    reject(invoke.replace('roots(z,x,y)', 'roots(z,y,x)'), '40:19', 'code 6)')
    reject(invoke.replace('d -> L', 'a -> L'), '42:37', 'code 6)')
    reject(invoke.replace('d -> L', 'e -> E'), '42:42', 'no parameter with this label')
    reject(invoke.replace('Triple[U,V,W]) -> Triple[U,V,W]', 'Triple[U,V,W]) -> Triple[U,W,V]')
           .replace('pair.fixed -> fixed, pair.after -> after', 'pair.after -> fixed, pair.fixed -> after'),
           '37:5', 'code 2)')



def boundaries():
    # A private role cannot stand in for two independent obligations, or
    # for a fresh role if it is already the receiver. A single shared store
    # can support two equal inputs without admitting their split use.
    same_method = invoke.replace('Triple[U,V,W]', 'Triple[U,V,V]').replace('const owner W,', '')
    reject(same_method, '37:5', 'code 2)')
    observe(same_method.replace('Triple[T,e,f]', 'Triple[T,e,e]').replace('make Tree in f', 'make Tree in e'), result)
    reject(local_run.replace('Roots[U,g]', 'Roots[U,Y]').replace('const owner U]]', 'const owner U,const owner Y]]'),
           '16:5', 'code 2)')
    reject(local_run.replace('roots(x,y)', 'roots(x,x)'), '21:20', 'code 6)')
    reject(invoke.replace('const owner V,const owner U', 'owner V,const owner U'), '37:5', 'code 2)')
    reject(invoke.replace('Triple[T,e,f] -> Triple[T,e,f]', 'Triple[T,e,f] -> Triple[T,f,e]'), '37:5', 'code 2)')
    reject(invoke.replace('y:const Tree in F,x:const Tree in E,', 'x:const Tree in E,')
           .replace('adapt(y,x,inspect)', 'adapt(x,inspect)'), '23:37', 'an owner requires an input that selects it')
    reject(invoke.replace('action read = adapt(y,x,inspect);',
                          'action selected = adapt(y,x,inspect);\n    action read = adapt(x,y,selected);'),
           '39:19', 'code 6)')
    observe(invoke.replace('read(in1)', 'read(in1) where [a]'), result)
    observe(invoke.replace('adapt(y,x,inspect)', 'adapt(x -> x,y -> y,inspect -> b)'), result)
    observe(invoke.replace('adapt(y,x,inspect)', 'adapt(y,x,adapt(y,x,inspect))'), result)
    observe(local_run.replace('return { pair.before', 'assert self.n == 1;\n    return { pair.before'), small)
    # The new readers must still reject an obsolete inner introducer.
    reject(two.replace('∀[const owner L]', 'where [const owner L]', 1), '10:51', 'generic declarations use')


base()
if args.stage == 'trial':
    declarations()
    forwarding()
    calls()
    boundaries()
print(args.stage, dict(counts))
