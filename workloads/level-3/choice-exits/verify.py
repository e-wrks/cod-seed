"""Check the two private stages. The target programs are ordinary CoD sources."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from subprocess import run
from tempfile import mkdtemp
import os
import resource
import sys

import cases
import model

resource.setrlimit(resource.RLIMIT_STACK, (64 << 20, resource.getrlimit(resource.RLIMIT_STACK)[1]))
work = Path(sys.argv[1]).resolve()
modes = ('--check-declarations', '--emit-c-provider', '--run')
exits = 'this checked exception must be caught or declared'
mismatch = 'operand checking failed (code 2)'
stops = {
    'Unary': ('19:18', mismatch),
    'Field': ('17:5', 'operand checking failed (code 186)'),
    'Inline': ('84:35', 'completion checking failed (code 3)'),
    'NoSupply': ('118:1', 'this scalar symbol supply is unproved'),
}
for kind in ('Build', 'Syntax'):
    stops['Missing' + kind] = ('82:18', exits)
    stops['Narrow' + kind] = ('108:5', mismatch)
    stops['Second' + kind] = ('109:5', mismatch)
    for arm in ('left', 'right'):
        stops['Only' + kind + arm] = ('112:11', exits)


def matrix_rows():
    for states in product('eczst', repeat=3):
        children = [model.leaf(*args) for args in zip('xwq', states)]
        for left in (True, False):
            visits, result, cursor, offset, tokens = model.observe(model.grouped(children, left))
            row = [word for i in range(len(visits)) for word in (10*i+10, 10*i+15)]
            if offset is None:
                yield row + [dict(x=117, w=243, q=151)[result], cursor], None
            else:
                outcome = (2 if cursor == 0 else 0) + int(result is None)
                yield row + [0, cursor, outcome, offset], ''.join(tokens)


def session_rows(name):
    # Explicit observations independent of the finite model.
    for mode in range(9):
        labelled = name in ('Inner', 'Whole', 'Adapted', 'AdaptedWhole')
        if labelled and mode in (1, 2):
            continue
        for _ in range(1 if labelled else 2):
            row = [10, 15]
            if mode == 1:
                yield row + [117, 0], None
                continue
            if mode == 2:
                yield row + [20, 25, 243, 0], None
                continue
            if mode in (4, 8):
                cursor, outcome, expected = 1, 1, 'x'
            elif mode == 3:
                cursor, outcome, expected = 0, 2, 'y'
            else:
                row += [20, 25, 30, 35]
                if mode in (6, 7):
                    cursor, outcome, expected = 1, 0, 'y'
                else:
                    cursor, outcome, expected = 0, 2, 'y'
                    if name not in ('Whole', 'AdaptedWhole') and mode == 0:
                        expected += 'x'
                    if name not in ('Inner', 'Whole', 'AdaptedWhole'):
                        expected += 'w'
            yield row + [0, cursor, outcome, cursor], expected
            if name == 'Recovery':
                yield [1, 2 if cursor else 0, cursor], expected


def compare(name, words):
    if name == 'Cold':
        assert words == [9]
        return
    if name == 'Fault':
        assert words == [9] + [10,15,20,25,30,35,91,41,0]*2 + [10,15,20,25,30,35,91,41,1]*2
        return
    if name == 'FieldDirect':
        assert not words
        return
    if name in ('aa', 'ab', 'ba', 'bb', 'Mini'):
        assert words == [41]
        return
    if name == 'Flag':
        assert words == [10, 0, 10, 20, 1]
        return
    if name in ('Pending', 'Captured'):
        assert words == [
            10,20,11,12,0,0,0,120,121,99, 10,11,20,0,0,0,121,99,
            10,20,11,12,0,1,1,121,99,     10,11,20,0,1,1,121,99,
            10,20,11,12,91,41,0,          10,11,91,41,0,
            10,20,11,12,91,41,1,          10,11,91,41,0,
        ], words
        return
    if name == 'Reentry':
        assert words == [9] + [10,10,15,20,25,244,0,99,9,15,20,25,30,35,0,0,2,0,119,120,121,99]*2
        return
    assert words[0] == 9
    at = 1
    rows = matrix_rows() if name == 'Matrix' else session_rows(name)
    for index, (prefix, expected) in enumerate(rows):
        end = words.index(99, at)
        row = words[at:end]
        assert row[:len(prefix)] == prefix, (name, index, row, prefix)
        assert sorted(row[len(prefix):]) == sorted(map(ord, expected or '')), (name, index, row, expected)
        at = end + 1
    assert at == len(words)


def suite():
    for name, src in cases.probes():
        if name in ('aa', 'ab', 'ba', 'bb', 'Mini', 'Unary', 'Mixed', 'Pending', 'Captured', 'Flag'):
            error = stops.get(name)
            if name in ('ab', 'ba'):
                error = ('16:23', 'generic call instantiation')
            if name == 'Mixed':
                error = ('82:18', 'generic call instantiation')
            yield 'base', name, src, error
        yield 'trial', name, src, stops.get(name)


def exercise(args):
    stage, name, src, error = args
    folder = work / 'cases' / stage / name
    folder.mkdir(parents=True, exist_ok=True)
    source = folder / (name + '.cod')
    source.write_text(src)
    tool = work / stage / 'build/bin/cod-booter'
    output = Path(mkdtemp(prefix='providers-', dir=folder))
    for mode in modes:
        cmd = [tool, mode, source]
        if mode == '--emit-c-provider':
            cmd.append(output)
        p = run(cmd, capture_output=True, text=True)
        (folder / (mode[2:] + '.log')).write_text(p.stdout + p.stderr)
        reason = stage, name, mode, p.returncode, p.stderr[:600]
        stop = error
        if name == 'Captured' and mode != '--run':
            stop = ('81:13', 'completion checking failed (code 3)')
        if stop:
            location, message = stop
            assert p.returncode in (1, 8) and f':{location}: error: {message}' in p.stderr, reason
            assert not p.stdout and not list(output.iterdir()), reason
            if message == exits and mode != '--run':
                later = f':{len(src.splitlines())}:26: error: {message}'
                assert p.returncode == 8 and 'diagnostic coverage incomplete' in p.stderr, reason
                assert p.stderr.find(later) > p.stderr.index(message) and p.stderr.count('error:') == 2, reason
        else:
            assert p.returncode == 0 and not p.stderr, reason
            if mode == '--emit-c-provider':
                assert (output / 'cod_providers.c').is_file(), reason
            if mode == '--run':
                compare(name, list(map(int, p.stdout.split())))
    if not error and name in ('aa','ab','Mixed','Inferred','Inner','Whole','Adapted','AdaptedWhole','Pending','Matrix','Flag'):
        obj = folder / 'client.o'
        run([tool,source,obj], check=True)
        text = run(['size',obj], check=True, text=True, capture_output=True).stdout.splitlines()[1].split()[0]
        print(stage, name, 'lines', len(src.splitlines()), 'object text', text, flush=True)
    return stage, 'split' if name == 'Captured' else 'rejected' if error else 'accepted'


if __name__ == '__main__':
    assert __debug__
    model.check()
    with ThreadPoolExecutor(int(os.getenv('JOBS', '4'))) as pool:
        outcomes = Counter(pool.map(exercise, suite()))
    print(outcomes, 'x', len(modes), '=', sum(outcomes.values()) * len(modes), 'commands')
