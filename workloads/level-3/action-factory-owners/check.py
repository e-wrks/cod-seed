"""Owner scope at an unused local factory. Run the same inputs on both private drivers."""
from collections import Counter
from itertools import product
from pathlib import Path
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
tool = Path(sys.argv[1]).resolve()
baseline = sys.argv[2:] == ['--baseline']
assert len(sys.argv) == 2 or baseline
case = (here / 'Case.cod').read_text()
prelude, _ = case.split('proc adapt(')
end = 'behave @print(41:UInt64);\n'
later = 'func later() -> UInt64 { return (2:Int64) }\n'
mixed = 'cannot exchange a fixed owner with a fresh invocation owner'
fixed = 'requires a different fixed owner'
output = 'changes a dependency on a fixed owner'
names = 'competing invocation names'
positions = 'competing invocation positions'
dependency = 'depends on a different input owner'
modes = ('--check-declarations', '--emit-c-provider', '--run')
counts = Counter()
outcomes = Counter()


def run(label, src, reason='', *, site='return b', notes=(), old=None, cap=None):
    expected = old if baseline and old is not None else reason
    outcomes[expected or 'accept'] += 1
    for mode in modes:
        with tempfile.TemporaryDirectory() as temp:
            d = Path(temp)
            file = d / 'Case.cod'
            file.write_text(src)
            dest = d / 'provider'
            dest.mkdir()
            cmd = [tool]
            if cap:
                cmd.extend(['--max-diagnostics', str(cap)])
            cmd.extend([mode, file])
            if mode == '--emit-c-provider':
                cmd.append(dest)
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
            text = proc.stderr.replace(str(file) + ':', '')
            errors = [line for line in text.splitlines() if ': error:' in line]
            ok = not proc.stdout and not list(dest.iterdir())
            if expected:
                row = next(i for i, s in enumerate(src.splitlines(), 1) if site in s)
                col = src.splitlines()[row - 1].index(site) + 1
                more = mode != '--run' and later in src and cap != 1
                ok = (ok and 0 < proc.returncode < 128 and len(errors) == 1 + int(more)
                      and errors[0].startswith(f'{row}:{col}: error:') and expected in errors[0])
                if more:
                    ok = ok and errors[1].startswith(f'{len(src.splitlines())}:33: error:') and 'code 10)' in errors[1]
                if not baseline:
                    ok = ok and all(item in text for item in notes)
                    if reason in (mixed, fixed, output):
                        ok = ok and 'Declare the action result' not in text
            else:
                ok = proc.returncode == 0 and not errors and proc.stdout == ('41\n' if mode == '--run' else '')
                if mode == '--emit-c-provider':
                    ok = ok and all((dest / f'cod_providers.{ext}').stat().st_size for ext in ('c', 'h'))
            if not ok:
                raise SystemExit(f'{label} {mode} expected {expected or "41"} {notes}, exit {proc.returncode}\n'
                                 f'{proc.stdout}{text}\n{src}')
            counts[mode] += 1


def signature(roles, binders, result=None, owner='G', view='Roots'):
    return (f'[view {view}[{roles}] -> {view}[{result or roles}] where ['
            + ','.join('const owner ' + name for name in binders) + f']] with Parsing in {owner}')


def adapt(b, promise, extra=False, a=None, reverse=False, header=prelude):
    params = ['x:const Tree in E'] if extra else []
    if a:
        params.extend(['useA:bool', 'action a:' + a])
    params.append('action b:' + b)
    src = header + 'proc adapt(' + ',\n    '.join(params) + ')\n'
    if promise:
        src += '    -> action' + promise + '\n'
    src += '    where [const owner G' + (',const owner E' if extra else '') + '] {\n'
    if a:
        src += '    if (useA) { return ' + ('b' if reverse else 'a') + ' }\n'
    return src + '    return ' + ('a' if reverse else 'b') + '\n}\n' + end


def one():
    for left in (True, False):
        def pair(inner, outer='G'):
            return f'{inner},{outer}' if left else f'{outer},{inner}'
        public = signature(pair('Before'), ['Before'])
        good = pair('U')
        swapped = ','.join(reversed(good.split(',')))
        bad = adapt(signature(swapped, 'U'), public)
        if left:
            assert bad == case and bad.splitlines()[10] == '    return b'
        run('fixed versus fresh', bad, mixed, old='', notes=(
            '9:8: note: Input role 1 requires owner ' + ('Before' if left else 'G'),
            '11:5: note: Input role 1 uses owner ' + ('G' if left else 'U')))
        run('rename', adapt(signature(swapped.replace('U', 'L'), 'L'), public), mixed, old='')
        run('unchanged G', adapt(signature(good, 'U'), public))
        run('unchanged G alongside E', adapt(signature(good, 'U'), public, True))
        run('independent E', adapt(signature(pair('U', 'E'), 'U'), public, True), fixed, old='',
            notes=(f'Input role {2 if left else 1} requires owner G', f'Input role {2 if left else 1} uses owner E'))
        run('unchanged E', adapt(signature(pair('U', 'E'), 'U'), signature(pair('Before', 'E'), ['Before']), True))
        run('valid changed dependency', adapt(signature(good, 'U', swapped),
            signature(pair('Before'), ['Before'], ', '.join(reversed(pair('Before').split(','))))))
        if not baseline:
            run('result only', adapt(signature(good, 'U', swapped), public), output,
                notes=('Result component 1',))
            run('result only E', adapt(signature(good, 'U', pair('U', 'E')), public, True), output,
                notes=(f'Result component {2 if left else 1}', 'uses owner E'))
            for cap in (None, 1, 2):
                run('later independent error', bad + later, mixed, cap=cap)


def branches():
    for good, swapped in (('L,G', 'G,L'), ('G,L', 'L,G')):
        a = signature(good, 'L')
        for rev in (False, True):
            for written in (False, True):
                def produce(b, extra=False):
                    return adapt(b, a if written else None, extra, a, rev)
                blame = 'return a' if rev and not written else 'return b'
                run('agreement', produce(a))
                run('opposite scope', produce(signature(swapped, 'L')), mixed,
                    site=blame, old='' if written else names)
                run('distinct fixed owners', produce(signature(good.replace('G', 'E'), 'L'), True),
                    fixed, site=blame, old='' if written else names)
                run('public spelling', produce(signature(good.replace('L','U'), 'U')),
                    '' if written else names, site=blame)
                if not baseline:
                    run('output dependency', produce(signature(good, 'L', swapped)) + later, output,
                        site=blame, notes=('Result component 1',))
                    run('scope before names', produce(signature(swapped.replace('L', 'U'), 'U')) + later,
                        mixed, site=blame)


def permutations():
    header = prelude.replace('Roots[owner L,owner R]', 'Triple[owner L,owner F,owner R]').replace(
        '    const ref after:', '    const ref fixed:const Tree in F,\n    const ref after:')
    a = signature('L,G,R', 'LR', view='Triple')
    for rev in (False, True):
        for explicit in (False, True):
            def produce(b):
                return adapt(b, a if explicit else None, a=a, reverse=rev, header=header)
            peer = 'return a' if rev and not explicit else 'return b'
            run('mixed agreement', produce(a))
            run('private permutation', produce(signature('V,G,U', 'UV', view='Triple')),
                '' if explicit else names, site=peer)
            run('mixed positions', produce(signature('L,G,R', 'RL', view='Triple')),
                '' if explicit else positions, site=peer, notes=() if explicit else
                ('Invocation position 1 binds L', 'Invocation position 1 binds R'))
            run('mixed names', produce(signature('L,G,U', 'LU', view='Triple')),
                '' if explicit else names, site=peer, notes=() if explicit else
                ('Input role 3 binds R', 'Input role 3 binds U'))
            if not baseline:
                run('mixed output fixed moved', produce(signature('L,G,R', 'LR', 'L,R,G', view='Triple')),
                    output, site=peer, notes=('Result component 2',))
                run('mixed output fresh crossed', produce(signature('L,G,R', 'LR', 'R,G,L', view='Triple')),
                    dependency, site=peer, notes=('Result component 1',))
                run('mixed input fixed moved', produce(signature('L,R,G', 'LR', view='Triple')),
                    mixed, site=peer, notes=('Input role 2',))


def forwarded():
    # H is instantiated at publish's call. Its spelling must never
    # enter the public list or stand in for the actual G.
    helper = '''proc publish(action reader:[view Roots[U,H] -> Roots[U,H] where [const owner U]] with Parsing in H)
    -> action[view Roots[L,H] -> Roots[L,H] where [const owner L]] with Parsing in H
    where [const owner H] { return reader }
'''
    a = signature('L,G', 'L')
    for rev in (False, True):
        for explicit in (False, True):
            src = adapt(a, a if explicit else None, a=a, reverse=rev, header=prelude + helper)
            src = src.replace('return a', 'return publish(a)')
            run('forwarded receiver', src, old=names if not explicit else '',
                site='return publish(a)' if rev else 'return b')
            if not baseline:
                bad = src.replace('action b:[view Roots[L,G] -> Roots[L,G]',
                                  'action b:[view Roots[G,L] -> Roots[G,L]')
                run('forwarded conflict', bad, mixed,
                    site='return publish(a)' if rev and not explicit else 'return b')


def through_loan():
    # The separately named F comes from x, in either argument order.
    # A coincident spelling in the caller provides no such proof.
    reader = 'action reader:' + signature('U,F', 'U', owner='H')
    peer = signature('L,E', 'L')
    for action_first in (False, True):
        params = [reader, 'x:const Tree in F'] if action_first else ['x:const Tree in F', reader]
        call = 'publish(a,x)' if action_first else 'publish(x,a)'
        helper = ('proc publish(' + ', '.join(params) + ')\n    -> action' + signature('L,F', 'L', owner='H')
                  + '\n    where [const owner H,const owner F] { return reader }\n')
        for rev, written, wrong in product((False, True), repeat=3):
            left = signature('L,G', 'L') if wrong else peer
            src = adapt(peer, peer if written else None, True, left, rev, prelude + helper)
            src = src.replace('return a', 'return ' + call)
            if baseline:
                run('old forwarded fixed F', src, '' if written else names,
                    site='return ' + call if rev else 'return b')
                continue
            failure = 'code 6)' if wrong else ''
            run('established F via x', src, failure, site=call)
            # Use the same spelling E for two different outer declarations.
            run('separate declarations', src.replace('U,F', 'U,E').replace('L,F', 'L,E')
                .replace('in F,', 'in E,').replace('in F)', 'in E)').replace('owner F]', 'owner E]'),
                failure, site=call)


def fixed_positions():
    # Keep G and E fixed simultaneously. An output may mention either one.
    extra = (here / 'TwoExtra.cod').read_text()
    run('two extra fixed roles', extra, 'outside the supported compiler profile', site='action b:', old='')
    run('repeated E', extra.replace('L,E,F', 'L,E,E'))
    both = extra.replace('L,E,F', 'L,E,G')
    run('receiver and E', both)
    if not baseline:
        run('two fixed positions exchanged', both.replace('L,E,G', 'L,G,E', 2), fixed,
            notes=('Input role 2 requires owner E', 'Input role 2 uses owner G'))
        run('two fixed results exchanged', both.replace('-> Triple[L,E,G]', '-> Triple[L,G,E]', 1),
            output, notes=('Result component 2 requires owner E', 'Result component 2 uses owner G'))
        run('repeated role mismatch', both.replace('L,E,G', 'L,E,E', 2), fixed,
            notes=('Input role 3 requires owner G', 'Input role 3 uses owner E'))


def local_binding():
    # This probe has no factory. It isolates the earlier local binding path.
    local = (here / 'Local.cod').read_text()
    run('concrete fixed local limit', local, 'code 2)', site='action b:')
    run('concrete fresh local', local.replace('Roots[U,g]', 'Roots[U,V]').replace(
        'Roots[U,G]', 'Roots[U,V]').replace('const owner U]', 'const owner U,const owner V]'))


if __name__ == '__main__':
    one()
    branches()
    permutations()
    forwarded()
    through_loan()
    fixed_positions()
    local_binding()
    print(dict(counts), dict(outcomes), flush=True)
