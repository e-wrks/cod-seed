"""Compare the private trial or replay its 7bc0ded baseline."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
tool = Path(sys.argv[1]).resolve()
baseline = sys.argv[2:] == ['--baseline']
assert baseline or len(sys.argv) == 2
scoped = here.parent / 'scoped-unification'
original = here.parents[1] / 'level-2' / 'knowhow'
modes = ('--check-declarations', '--emit-c-provider', '--run')
counts = dict.fromkeys(modes, 0)
profile = 'generic call instantiation is outside the supported compiler profile'


def change(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new)


def check(label, source, output=None, error=None, later=False):
    path = root / 'Run.cod'
    path.write_text(source)
    for mode in modes:
        with tempfile.TemporaryDirectory() as dest:
            cmd = [tool, mode, path]
            if mode == modes[1]:
                cmd.append(dest)
            result = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
            message = result.stderr + result.stdout
            if error:
                ok = 0 < result.returncode < 128 and re.search(error, message) is not None
                if mode == modes[1]:
                    ok = ok and not list(Path(dest).iterdir())
                if later and mode != modes[2]:
                    last = 'code 10)'
                    ok = (ok and result.returncode == 8 and 'coverage incomplete' in message
                          and last in message and re.search(error, message).start() < message.index(last))
            else:
                ok = result.returncode == 0
                if mode == modes[2]:
                    ok = ok and result.stdout.split() == output.split()
                if mode == modes[1]:
                    ok = ok and all((Path(dest) / ('cod_providers.' + ext)).stat().st_size > 0 for ext in ('c', 'h'))
            if not ok:
                raise SystemExit(f'{label} {mode} expected {output or error} got {result.returncode}\n{message}\n{source}')
            counts[mode] += 1


def place(provider, client, local):
    headline = 'using "./Fees.cod" fee as charge;'
    if local:
        return change(client, headline, provider.replace('export ', '').replace(' fee(', ' charge('))
    (root / 'Fees.cod').write_text(provider)
    return client


def fee_cases():
    amount = (here / 'Fees.cod').read_text()
    boolean = (here / 'bool-overload.inc').read_text()
    main = (here / 'Run.cod').read_text()
    supplied = ' where [red -> L,blue -> U]'
    for local in (False, True):
        for index, provider in enumerate((amount, boolean + amount, amount + boolean)):
            for named in (False, True):
                tag = (local, index, named)
                client = place(provider, main, local)
                if named:
                    client = change(client, 'x,z,1:UInt64', 'z -> b,x -> a,1:UInt64 -> tier')
                check((tag, 'inferred'), change(client, supplied, ''), '1731')
                if baseline and not local and index == 0:
                    check((tag, 'before'), client, error='9:52:.*code 2' if named else '9:56:.*' + profile)
                else:
                    check((tag, 'given'), client, '1731')
                if baseline:
                    continue
                for explicit in ('red,blue', 'blue -> U,red -> L', 'blue -> U'):
                    check((tag, explicit), change(client, supplied, f' where [{explicit}]'), '1731')
                for wrong in ('blue -> L,red -> U', 'red -> Q,blue -> U', 'red -> L,red -> L',
                              'red,blue,red', 'UInt64 -> L', 'red -> L,red -> U'):
                    bad = change(client, supplied, f' where [{wrong}]')
                    later = wrong in ('blue -> L,red -> U', 'red -> Q,blue -> U', 'red -> L,red -> L')
                    if later:
                        bad += 'func later() -> UInt64 { return (2:Int64) }\n'
                    check((tag, wrong), bad, error=r'Run.cod:\d+:\d+: error: .*code (2|5|6|9)\)', later=later)
            if not baseline and index:
                # Show that the competitor is real on a matching input.
                driver = change(main, 'x,z,1:UInt64', 'x,x,true')
                check((local, index, 'Boolean'), place(provider, change(driver, supplied, ' where [red -> R]'), local), '34')
        if baseline:
            continue
        reordered = change(amount, 'const owner L, const owner U', 'const owner U, const owner L')
        source = place(reordered, main, local)
        check(('reordered', local), source, '1731')
        check(('reordered positions', local), change(source, supplied, ' where [blue,red]'), '1731')
        check(('old order', local), change(source, supplied, ' where [red,blue]'), error='code [26]')
        flat = 'export func fee(flat:UInt64) -> UInt64 { return flat }\n'
        closed = place(flat, change(main, 'x,z,1:UInt64', '1:UInt64'), local)
        check(('closed', local), change(closed, supplied, ''), '1')
        check(('no owner slots', local), closed, error='code [29]')
        numeric = (scoped / 'Fees.cod').read_text()
        driver = (scoped / 'Audit.cod').read_text()
        check(('numeric', local), place(numeric, driver, local), '1731 60 3143')
        for operands in ('x,y,1:UInt8', 'y -> b,x -> a,1:UInt8 -> tier'):
            for clause in ('red -> L,red -> U', 'red -> U'):
                alternative = change(driver, 'charge(x,y,1:UInt8)', f'charge({operands}) where [{clause}]')
                check(('numeric', local, operands, clause), place(numeric, alternative, local), '1731 1743 3143')
    # A facade can change the operation's public name twice. Its owner
    # labels remain in the spelling table of the original declaration.
    (root / 'Fees.cod').write_text(amount)
    (root / 'Forward.cod').write_text('export from "./Fees.cod" fee as duty;\n')
    via = change(main, '"./Fees.cod" fee', '"./Forward.cod" duty')
    for named in (False, True):
        source = change(via, 'x,z,1:UInt64', 'z -> b,x -> a,1:UInt64 -> tier') if named else via
        check(('forward inferred', named), change(source, supplied, ''), '1731')
        if baseline:
            check(('forward before', named), source, error='9:52:.*code 2' if named else '9:56:.*' + profile)
        else:
            check(('forward explicit', named), source, '1731')
            check(('forward wrong', named), change(source, supplied, ' where [blue -> L,red -> U]'), error='code 2')
    print('Fee comparisons', counts, flush=True)


def effects():
    provider = (here / 'Fees.cod').read_text().replace('export func', 'export proc')
    extra = (here / 'bool-overload.inc').read_text().replace('export func', 'export proc')
    main = (here / 'Run.cod').read_text()
    for local in (False, True):
        for needs in ('winner', 'competitor', 'competitor-first', 'none'):
            first = provider.replace('+ b', '+ @rate') if needs == 'winner' else provider
            other = extra.replace('+ b', '+ @rate') if needs.startswith('competitor') else ''
            order = other + first if needs == 'competitor-first' else first + other
            methods = 'export val symbol @rate:UInt64;\n' + order
            source = place(methods, main, local)
            if not local:
                source = 'using symbol "./Fees.cod" @rate;\n' + source
            if needs == 'competitor-first':
                source = change(source, 'x,z,1:UInt64', 'z -> b,x -> a,1:UInt64 -> tier')
            supplied = change(source, '    behave @print', '    effect @rate <- 59:UInt64;\n    behave @print')
            check(('supplied', local, needs), supplied, '1759' if needs == 'winner' else '1731')
            if needs == 'none':
                check(('unused', local), source, '1731')
            else:
                check(('unsupplied', local, needs), source, error='supply is unproved')
    print('With incoming requirements', counts, flush=True)


def diagnostics():
    # Two independent calls in the same body, its return and a later function.
    source = (here / 'Run.cod').read_text()
    source = change(source, '    behave @print(charge(x,z,1:UInt64) where [red -> L,blue -> U])',
                    """    charge(x,z,1:UInt64) where [blue -> L,red -> U]:void;
    charge(x,z,1:UInt64) where [red -> L,red -> L]:void;
    return (2:Int64)""")
    source = change(source, 'audit() -> void', 'audit() -> bool')
    source = change(source, 'audit();', 'func later() -> UInt64 { return (2:Int64) }')
    path = root / 'Errors.cod'
    path.write_text(source)
    shutil.copy(here / 'Fees.cod', root)
    for mode in modes[:2]:
        with tempfile.TemporaryDirectory() as dest:
            args = [tool, mode, path]
            if mode == modes[1]:
                args.append(dest)
            r = subprocess.run(args, text=True, capture_output=True, timeout=60)
            found = re.findall(r'Errors.cod:(\d+):(\d+): error: .*?code (\d+)\)', r.stderr)
            assert r.returncode == 8 and 'coverage incomplete' in r.stderr and not list(Path(dest).iterdir()), r
            assert found == [('9', '5', '2'), ('10', '5', '2'), ('11', '12', '10'), ('13', '33', '10')], r
    print('Both diagnostic walks matched 9:5, 10:5, 11:12 and 13:33', flush=True)


def boundary():
    # Keep the inner application fixed. Only the split-store outer call changes.
    for name in ('Vocabulary', 'Dimensions', 'ParcelOrder', 'Aliased'):
        shutil.copy(original / (name + '.cod'), root)
    inner = change((scoped / 'Infer.cod').read_text(), 'relation(a, b)', 'relation(a, b) where [U,V]')
    both = (scoped / 'Both.cod').read_text()
    facade = (original / 'Facade.cod').read_text()
    for aliased in (False, True):
        (root / 'Facade.cod').write_text(facade if not aliased else facade.replace(
            'ParcelOrder', 'Aliased').replace('CrossComparable', 'Across'))
        for moved in (False, True):
            header = change(inner, 'A, B, Relative[A,B], const owner U', 'const owner U,A,B,Relative[A,B]') if moved else inner
            (root / 'Infer.cod').write_text(header)
            arguments = [
                ('', None), ('shipping -> U', None), ('Parcel -> A', None),
                ('warehouse -> V,shipping -> U', None),
                ('shipping -> L,warehouse -> R', 'code 9'),
                ('shipping,warehouse', profile),
                ('Parcel,Limit,shipping,warehouse', 'code 5' if moved else None),
                ('shipping,Parcel,Limit,warehouse', None if moved else profile),
                ('Parcel,Limit,warehouse -> V', 'code 5' if moved else None),
                ('shipping,Parcel,Parcel,warehouse' if moved else 'Parcel,Parcel,shipping,warehouse', 'code 2'),
                ('warehouse,Parcel,Limit,shipping' if moved else 'Parcel,Limit,warehouse,shipping', 'code 5')]
            for clause, verdict in arguments:
                tail = f' where [{clause}]' if clause else ''
                source = change(both, 'warehouse.limit) of', 'warehouse.limit)' + tail + ' of')
                check(('outer', aliased, moved, clause), source, error=verdict,
                      output=None if verdict else '41 42 43 41 42 43')
    direct = (original / 'Direct.cod').read_text()
    check('direct', direct, '41 42 43')
    for args in ('shipping,warehouse', 'shipping -> L,warehouse -> R', 'shipping -> S,warehouse -> T'):
        check(('direct', args), change(direct, 'warehouse.limit) of', f'warehouse.limit) where [{args}] of'), error=profile)
    print('Including four-slot boundary and direct operation', counts, flush=True)


with tempfile.TemporaryDirectory() as scratch:
    root = Path(scratch)
    fee_cases()
    if not baseline:
        effects()
        diagnostics()
    boundary()
    defaults = original.parent / 'argument-defaults'
    for path in defaults.glob("*.cod"):
        shutil.copy(path, root)
    check('defaults and ranking', (defaults / 'CheckSelection.cod').read_text(), '41 41 41 41 41')
    check('written order', (defaults / 'CheckOrder.cod').read_text(), '1234 1111 1234')
    print('With unchanged default and evaluation order controls', counts, flush=True)
