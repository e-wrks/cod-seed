"""Matched checks, emitted code and private compiler costs. Linux, from repo root."""
from pathlib import Path
from statistics import median
from subprocess import run
from tempfile import TemporaryDirectory
from time import perf_counter_ns
import sys

here = Path(__file__).resolve().parent
before, after = (Path(s).resolve() for s in sys.argv[1:])
loans = (here / 'Fees.cod').read_text()
audit = (here / 'Audit.cod').read_text()
third = (here / 'Third.cod').read_text()
pipeline = (here / 'Pipeline.cod').read_text()
aligned = pipeline.replace('const owner G, const owner N, const owner S, owner P',
                          'const owner G, const owner S, owner P,const owner N')
exact = aligned.replace('owner Nodes]]', 'const owner Nodes]]')
plain = third
for suffix in (' where [s2 -> S,p2 -> P,n2 -> N]', ' where [arena -> N, s2 -> S, parsing -> P]'):
    assert suffix in plain
    plain = plain.replace(suffix, ' ' * len(suffix))


def section(obj):
    data = run(['size', '-A', obj], text=True, capture_output=True, check=True)
    return int(next(line.split()[1] for line in data.stdout.splitlines() if line.startswith('.text ')))


with TemporaryDirectory() as td:
    d = Path(td)
    (d / 'Fees.cod').write_text(loans)
    path = d / 'Use.cod'
    experiments = [
        ('third-before', before, third), ('third-explicit', after, third),
        ('third-inferred', after, plain), ('exact-before', before, exact),
        ('exact', after, exact), ('directional', after, aligned),
        ('permuted', after, pipeline), ('fees', after, audit),
        ('fees-explicit', after, audit.replace('charge(x,z,1:UInt8)', 'charge(x,z,1:UInt8) where [red,blue]'))]
    times = {name: [] for name, _, _ in experiments}
    # Warm each command then rotate the starting entry. Include process setup.
    for i in range(-1, len(experiments)):
        for name, tool, source in experiments[i:] + experiments[:i]:
            path.write_text(source)
            start = perf_counter_ns()
            run([tool, '--check-declarations', path], check=True)
            elapsed = perf_counter_ns() - start
            if i >= 0:
                times[name].append(elapsed)
    print('name,median_ms,text_bytes,individual_ms')
    for name, tool, source in experiments:
        path.write_text(source)
        obj = d / 'use.o'
        run([tool, path, obj], check=True)
        values = times[name]
        print(f'{name},{median(values)/1e6:.2f},{section(obj)},' + ' '.join(f'{v/1e6:.2f}' for v in values))
        run(['objcopy', '--dump-section', f'.text={d/name}', obj], check=True)
    for a, b in [('third-explicit', 'third-inferred'), ('exact', 'directional'), ('directional', 'permuted')]:
        print(a, b, 'identical text', (d / a).read_bytes() == (d / b).read_bytes())
    for t in [before, after]:
        print(t.name, 'driver.o text', section(t.parents[1] / 'driver.o'))
