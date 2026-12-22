"""Exercise the same received Counts element in checked and translated programs."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CLANG = ROOT / '.deps/llvm/bin/clang'
RUNTIME = ROOT / 'build/lib/libcod-runtime.a'
BASE = (HERE / 'Counts.cod').read_text()
RECEIVE = '    ref cell = counts[i]'
WRITE = '    counts[i] <- 9:UInt64'
GROW = '''    const ref growth = make Growth(1048576:UInt64, 7:UInt8) in r;
    assert growth[1048575:UInt64] == 7:UInt8;
'''


def regional(text, width):
    return text.replace('proc demo', 'region Store {}\narray Growth[UInt64]:UInt8;\nproc demo').replace(
        '    ref counts', f'    own region r:Store <- make region({width}:UInt64 -> ptr_bits) {{}};\n    ref counts'
    ).replace('17:UInt64)', '17:UInt64) in r;')


def cases():
    live = '9 41 17'
    yield 'Counts', BASE, live, 0
    yield 'Direct', BASE.replace(RECEIVE + '\n', '').replace('cell', 'counts[i]'), live, 0
    yield 'Grouped', BASE.replace(RECEIVE, '    ref cell = (counts[i])'), '17 9 17', 0
    dense = regional(BASE, 64).replace('region Store', '''data Dense { const ref values:Counts }
const func Dense.([])(index:UInt64) -> UInt64 { return self.values[index] }
region Store''').replace(RECEIVE, '''    const ref dense = make Dense in r { values = counts }
    ref cell = dense[i]''')
    yield 'IndexedValue', dense, '17 9 17', 0
    yield 'ByValue', BASE.replace('proc demo', 'func read(n:UInt64) -> UInt64 { return n }\nproc demo').replace(
        RECEIVE, '    ref cell = read(counts[i])'), '17 9 17', 0
    once = BASE.replace('proc demo', '''proc mark() -> UInt64 { behave @print(5:UInt64); return 0:UInt64 }
proc demo''').replace(RECEIVE, '    ref cell = counts[mark()]')
    yield 'Once', once, '5 ' + live, 0
    bounds = 'using "std:exceptions" IndexOutOfBoundsError;\n' + once.replace(
        'return 0:', 'return 2:').replace('    ref cell', '    try { ref cell').replace(
        '\n}\ndemo();', '\n    } catch (err:const IndexOutOfBoundsError) { behave @print(91:UInt64) }\n}\ndemo();')
    yield 'Bounds', bounds, '5 91', 0
    cleanup = BASE[:BASE.index('    behave @print(cell)')] + '''    defer { behave @print(counts[i]) }
    defer { cell <- 41:UInt64 }
    defer { behave @print(cell) }
    behave @print(saved)
}
demo();
'''
    yield 'Cleanup', cleanup, '17 9 41', 0
    yield 'Read', BASE.replace('ref counts =', 'ref counts:const Counts =').replace(
        WRITE + '\n', '').replace('    cell <- 41:UInt64\n', ''), '17 17 17', 0
    # Select the second element, change the index, write through the loan first.
    reverse = BASE[:BASE.index(WRITE)].replace('val i <- 0:', 'val i <- 1:') + '''    i <- 0:UInt64
    cell <- 9:UInt64
    behave @print(counts[1:UInt64])
    counts[1:UInt64] <- 41:UInt64
    behave @print(cell)
    behave @print(saved)
    assert counts[i] == 17:UInt64
}
demo();
'''
    yield 'Reverse', reverse, live, 0
    for width in (32, 64):
        yield f'Stable{width}', regional(BASE, width), live, 0
        yield f'Move{width}', regional(BASE, width).replace(WRITE, GROW + WRITE), live, 1
        yield f'Reverse{width}', regional(reverse, width).replace(
            '    cell <-', GROW + '    cell <-').replace('ref cell =', 'const ref cell ='), live, 1
        yield f'Once{width}', regional(once, width).replace(WRITE, GROW + WRITE), '5 ' + live, 1
        # Retaining the array's binding would follow the replacement.
        rebound = regional(BASE, width).replace(RECEIVE, '''    const ref original = counts
    ref cell:UInt64 in r = counts[i]''').replace(
            WRITE, '    counts = make Counts(2:UInt64, 53:UInt64) in r;\n' + GROW + '    original[i] <- 9:UInt64'
        ).replace('    behave @print(counts[i])', '''    behave @print(original[i])
    behave @print(counts[i])''')
        yield f'Rebound{width}', rebound, '9 41 53 17', 1
        yield f'Cleanup{width}', regional(cleanup, width).replace(WRITE, GROW + WRITE), '17 9 41', 1


def lexical_growth():
    for name, text, expected, _ in cases():
        if name in ('Counts', 'Cleanup'):
            source = text.replace('proc demo', 'array Growth[UInt64]:UInt8;\nproc demo')
            moved = source.replace(WRITE, GROW.replace(' in r;', ';') + WRITE)
            yield 'Lexical'+name, moved, expected, 1
            if name == 'Counts':
                copied = moved.replace(RECEIVE, RECEIVE + '\n    const ref other = cell')
                yield 'LexicalCopy', copied.replace('print(cell)', 'print(other)'), expected, 1


def rejected():
    readonly = BASE.replace('ref counts =', 'ref counts:const Counts =')
    yield 'DirectWrite', readonly, 'counts[i] <-'
    yield 'Inferred', readonly.replace(WRITE + '\n', ''), 'cell <-'
    yield 'Explicit', BASE.replace('ref cell =', 'ref cell:const UInt64 ='), 'cell <-'
    yield 'Strengthen', readonly.replace(WRITE + '\n', '').replace('ref cell =', 'ref cell:UInt64 ='), 'ref cell'
    yield 'Owner', regional(BASE, 64).replace(RECEIVE, '''    own region s:Store <- make region {};
    ref cell:UInt64 in s = counts[i]'''), 'ref cell'


def checked(driver, source, out, expected=None, bad=None):
    for mode, dest in [('--check-declarations', None), ('--emit-c-provider', out),
                       ('--emit-bc', out / 'app.bc'), ('', out / 'app.o'), ('--run', None)]:
        cmd = [driver, *([mode] if mode else []), source, *([dest] if dest else [])]
        r = run(cmd, cwd=source.parent, text=True, capture_output=True, timeout=20)
        if bad:
            assert r.returncode == 1 and not any(out.iterdir()) and not r.stdout, (out.name, r)
            reason = 'The actual owner disagrees' if out.name == 'Owner' else 'A writable place is required'
            assert f'__main__.cod:{bad}:5:' in r.stderr and reason in r.stderr, (out.name, r)
            continue
        assert r.returncode == 0 and not r.stderr, (out.name, r)
        assert r.stdout.split() == (expected.split() if mode == '--run' else []), (out.name, r)
        if dest == out:
            assert all((out / f'cod_providers.{suffix}').stat().st_size for suffix in ('c', 'h'))
        elif dest:
            assert dest.stat().st_size


def verify(driver):
    seed = driver.name == 'cod-seed'
    with TemporaryDirectory() as tmp:
        home = Path(tmp)
        (home / '.cod/packages').mkdir(parents=True)
        source = home / '__main__.cod'
        observer = ROOT / 'workloads/level-3/fixity-expressions/observe_move.c'
        run([CLANG, '-DTRACE_MOVES', '-c', observer, '-o', 'move.o'], cwd=tmp, check=True)
        for name, text, expected, moves in [*cases(), *lexical_growth()]:
            if seed and name == 'IndexedValue':  # Instance ([]) is outside trusted translation.
                continue
            out = home / name
            out.mkdir()
            source.write_text(text)
            if seed:
                run([driver, '--translate', source, '--emit-bc', out / 'app.bc'], cwd=tmp, check=True)
            else:
                checked(driver, source, out, expected)
            run([CLANG, '-O1', out / 'app.bc', RUNTIME, '-Wl,--wrap=mremap', 'move.o',
                 '-o', 'app'], cwd=tmp, check=True)
            r = run([home / 'app'], cwd=tmp, capture_output=True, text=True, timeout=20)
            assert r.returncode == 0 and r.stdout.split() == expected.split(), (name, r)
            assert r.stderr.splitlines() == ['large move'] * moves, (name, r)
            print(name, expected, 'moves', moves)
        if not seed:
            for name, text, site in rejected():
                out = home / name
                out.mkdir()
                source.write_text(text)
                line = text.count('\n', 0, text.index(site)) + 1
                checked(driver, source, out, bad=line)
                print(name, 'rejected at', line)


if __name__ == '__main__':
    for tool in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        verify(Path(tool).resolve())
