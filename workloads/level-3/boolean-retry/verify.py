"""Check the private comparison against its actual baseline and the two installed controls."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
from tempfile import mkdtemp
import os
import resource
import sys

import inputs as src

assert __debug__
resource.setrlimit(resource.RLIMIT_STACK, (64 << 20, resource.getrlimit(resource.RLIMIT_STACK)[1]))
work = Path(sys.argv[1]).resolve()
repo = Path(sys.argv[2]).resolve()
logs = Path(mkdtemp(prefix='results-', dir=work))
modes = '--check-declarations', '--emit-c-provider', '--run'
tools = dict(first=src.root/'build/bin/cod-booter', checked=src.root/'build/checked/bin/cod-booter',
             base=work/'base/build/bin/cod-booter', test=work/'test/build/bin/cod-booter')
desk = [51,52,53,0, 51,52,53,1, 51,52,59,1, 51,52,53,0]
earlier = [51,0, 51,52,1, 51,52,53,1, 51,52,53,0]
shipment = (src.here.parent/'native-action-bind/shipping/expected').read_text()
assert len(shipment.splitlines()) == 31
need = 'this scalar symbol supply is unproved'
proof = 'no selected knowhow implementation'
checked = 'this checked exception must be caught or declared'
wrong = 'operand checking failed (code 10)'
stops = {
    'Missing': [('48:21', proof), ('66:33', wrong)],
    'Ordinary': [('47:21', proof), ('65:33', wrong)],
    'OtherOrder': [('48:21', proof), ('65:33', wrong)],
    'NoEvidence': [('48:21', proof), ('51:22', proof), ('65:33', wrong)],
    'ThroughFormal': [('271:1', need)],
    'Later': [('141:33',wrong)],
    'Spelled': [('19:5','operand checking failed (code 2)')],
    'NoParent': [('43:5','operand checking failed (code 2)')],
    'Uncaught': [('24:13', checked), ('30:26', checked)],
}


def trace(s, a, d, team=3):
    if not s:
        return [51, 0]
    if a:
        return [51, 52, 1]
    return [51, 52, 50+team, d]


def predictions():
    results = {name: [] for name in ('Matrix', 'Lookup', 'Frozen', 'Fresh', 'Eager')}
    counts = Counter()
    for p, q in src.pairs:
        first, second = trace(*p), trace(*q)
        lookup = trace(*q, team=9)
        frozen = trace(*q[:2], p[2])
        eager = [51,52,53,second[-1]]
        counts['traces'] += lookup != second
        counts['answers'] += lookup[-1] != second[-1]
        counts['frozen'] += frozen[-1] != second[-1]
        counts['eager'] += eager != second
        results['Matrix'] += first + second
        results['Fresh'] += trace(*p, team=9) + lookup
        results['Lookup'] += first + lookup
        results['Frozen'] += first + frozen
        results['Eager'] += [51,52,53,first[-1]] + eager
    assert dict(counts) == dict(traces=16, answers=0, frozen=8, eager=48)
    print('64 ordered pairs, changes to call two', dict(counts))
    results['Prepared'] = [1,2,3] + results['Matrix']
    results['Explicit'] = results['Matrix']
    return results


def suite():
    original, clients, ship, compare, tail = src.stage(work, repo)
    sources = dict([*src.desk_cases(ship), *src.choices()])
    sources['Earlier'] = ship + tail
    sources['Explicit'] = src.explicit(compare)
    sources['Eager'] = src.explicit(compare.replace(
        'return stocked(article) && (preapproved(customer) || consult_supervisor(team))',
        'val a <- stocked(article); val b <- preapproved(customer); val c <- consult_supervisor(team); return a && (b || c)'))
    omissions = dict(src.missing(ship))
    sources['Supplied'] = omissions['Local'].replace(
        '    effect @stock <- 0', '    effect @on_duty <- 1:UInt64;\n    effect @stock <- 1')
    sources['ThroughFormal'] = sources['Matrix'].replace('    effect @on_duty <- duty;', '')
    sources['Later'] = omissions['Skipped'] + src.later
    for name, text in (sources | omissions).items():
        (clients / (name+'.cod')).write_text(text)
    common = [9,20,1,0,40,50,1]
    expected = dict(predictions(), Earlier=earlier, shipment=list(map(int, shipment.split())),
                    Desk=desk, Marker=[], Supplied=[51,1], Marked=[1,2,3]+desk, Reversed=[3,2,1]+desk, Cold=[], Loan=[51,0],
                    Common=common, Plain=common, Swapped=common, Reverse=[9,0,20,1,40,50,1],
                    Three=[9,10,20,30,1,10,0], ReverseThree=[9,10,0,10,20,30,1], Fault=[1,2,9,11,21,41])
    expected['Inferred'] = expected['Renamed'] = expected['Fault']
    for stage in ('first','checked','base','test'):
        folder = original if stage in ('first','checked') else clients
        for name in ('Earlier','shipment'):
            yield stage, folder, name, expected[name], []
    # Preserve the former unproved admissions, including emitted providers.
    old = dict(Skipped=[51,0], Preapproved=[51,52,1], Entered=[51,52,53,0], Expired=[51,0], Withoutstock=[51,0]*4,
               Withoutapproval=desk, Withouton_duty=desk, Raw=[52,1], Inline=[51,0], Named=[51,0], Local=[51,0])
    for name, text in omissions.items():
        yield 'base', clients, name, old[name], []
        yield 'test', clients, name, None, [(f'{len(text.splitlines())}:1', need)]
    for name in sources:
        if name != 'Earlier':
            yield 'test', clients, name, expected.get(name), stops.get(name, [])
    for name in ('Ordinary', 'Desk', 'Common', 'Matrix', 'Fault', 'Marked'):
        yield 'base', clients, name, expected.get(name), stops.get(name, [])[:1]


def size(path):
    table = run(['size','-A',path], text=True, capture_output=True, check=True).stdout
    return {row.split()[0]: int(row.split()[1]) for row in table.splitlines() if row.startswith(('.text ','.rodata '))}


def check(task):
    stage, folder, name, expected, errors = task
    tool = tools[stage]
    path = folder / (name+'.cod')
    out = logs / stage / name
    providers = out / 'providers'
    providers.mkdir(parents=True)
    for mode in modes:
        cmd = [tool, mode, path]
        if mode == '--emit-c-provider':
            cmd.append(providers)
        p = run(cmd, capture_output=True, text=True)
        (out / (mode[2:]+'.log')).write_text(p.stdout+p.stderr)
        why = stage, name, mode, p.returncode, p.stderr[:650]
        diagnostics = errors[:1] if mode == '--run' else errors
        if name in ('Marked','Reversed') and mode != '--run':
            diagnostics = [('134:20','operand checking failed (code 5)')]
        if diagnostics:
            assert not p.stdout and not list(providers.iterdir()), why
            incomplete = len(diagnostics) > 1 or (name == 'Later' and mode != '--run')
            assert p.returncode == (8 if incomplete else 1), why
            found = [row for row in p.stderr.splitlines() if ': error:' in row]
            assert len(found) == len(diagnostics), why
            for row, (pos, message) in zip(found,diagnostics):
                assert f'{name}.cod:{pos}: error: {message}' in row, why
            if incomplete:
                assert 'diagnostic coverage incomplete' in p.stderr, why
        else:
            assert p.returncode == 0 and not p.stderr, why
            if mode == '--emit-c-provider':
                assert (providers/'cod_providers.c').is_file(), why
            if mode == '--run':
                assert p.stdout == ''.join(f'{k}\n' for k in expected), (why, p.stdout[:160])
                if name == 'shipment':
                    assert p.stdout == shipment
    if name in ('Common','Desk','Matrix','Explicit','Fault','Three'):
        obj = out/'client.o'
        run([tool, path, obj],check=True)
        print(stage, name, size(obj), flush=True)
    return stage, 'split' if name in ('Marked','Reversed') else 'reject' if errors else 'pass'


if __name__ == '__main__':
    tasks = list(suite())
    for stage in ('base','test'):
        print(stage, size(tools[stage]))
    with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
        counts = Counter(pool.map(check,tasks))
    print(counts, len(tasks)*3, 'commands plus object measurements', logs)
