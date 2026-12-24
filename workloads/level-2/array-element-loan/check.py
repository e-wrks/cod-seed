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


AXES = ('UInt8', 'UInt32', 'Axis32', 'Axis64')
ROWS = (HERE / 'Rows.cod').read_text()


def with_axis(source, axis, intrinsic=False):
    brand = f'type {axis} =: UInt{axis[4:]};\n' if axis.startswith('Axis') else ''
    if 'array Rows' in source:
        return source.replace('array Rows[UInt32]', brand + f'array Rows[{axis}]').replace('1:UInt32', '1:'+axis)
    name = f'array[UInt64, {axis}]' if intrinsic else 'Counts'
    declaration = '' if intrinsic else f'array Counts[{axis}]:UInt64;'
    return source.replace('array Counts[UInt64]:UInt64;', brand + declaration).replace(
        'Counts', name).replace('val i <- 0:UInt64', 'val i <- 0:'+axis)


def narrow(source, kind):
    for n in (17, 9, 41):
        source = source.replace(f'{n}:UInt64', f'{n}:{kind}')
    # Observe the write through an ordinary independent read before widening.
    source = source.replace('    behave @print(counts[i])', '    val current <- counts[i]\n    behave @print(current)')
    for operand in ('cell', 'current', 'saved'):
        source = source.replace(f'print({operand})', f'print({operand}:UInt64)')
    return source.replace('array Counts[UInt64]:UInt64;', f'array Counts[UInt64]:{kind};')


def byte_cells(seed):
    cells = (HERE / 'Cells.cod').read_text()
    yield 'Neighbors', cells, '9 5 41 17', 1
    yield 'Last', cells.replace('12:UInt64', '3:UInt64').replace(
        'ref chosen = a[1]', 'ref chosen = a[2]'), '17 5 9 41', 1
    # The trusted translator still uses fixed lexical storage for this rebind.
    yield 'Reselect', cells.replace('    behave @print(alias', '    chosen = a[0]\n    behave @print(alias'), '9 41 9 17', int(not seed)
    for width in (32, 64):
        for kind, axis in [('UInt8', 'UInt32'), ('UInt32', 'UInt64')]:
            source = cells.replace('Cells[UInt32]:UInt8', f'Cells[{axis}]:{kind}')
            source = source.replace('proc demo() -> void {', 'region Store {}\nproc demo() -> void {\n'
                                    f'    own region r:Store <- make region({width}:UInt64 -> ptr_bits) {{}}')
            source = source.replace('0:UInt8)', f'0:{kind}) in r').replace('7:UInt8)', '7:UInt8) in r')
            for value in (5, 9, 17, 41):
                source = source.replace(f'<- {value}:UInt8', f'<- {value}:{kind}')
            yield f'Neighbors{kind}Region{width}', source, '9 5 41 17', 1


def coordinates(seed):
    before = (HERE / 'Before.cod').read_text()
    yield 'BoundsBeforeInput', before, '71 91 17', 0
    yield 'PositionBeforeInput', before.replace('return 2:UInt32', 'return 1:UInt32'), '71 73 41', 0
    pick = (HERE / 'Pick.cod').read_text()
    replace = pick.replace('return 1:UInt32', 'assert a[0] == 53:UInt64\n    return 0:UInt32').replace(
        '    ref cell = a[pick(a)]', '    const ref spare = make Counts(1:UInt64, 53:UInt64)\n'
                                    '    ref cell = a[(a = spare).size + pick(a)]')
    for label, text, expected in [('Pick', pick, '71 17 41 17'), ('PickOriginal', replace, '71 17 41 53')]:
        yield label, text, expected, int(not seed)
        for width in (32, 64):
            placed = text.replace('    ref a =', f'    own region r:Store <- make region({width}:UInt64 -> ptr_bits) {{}}\n    ref a =')
            placed = placed.replace('17:UInt64)', '17:UInt64) in r').replace('53:UInt64)', '53:UInt64) in r')
            yield f'{label}{width}', placed, expected, 1
    live = '9 41 17'
    controls = {name: source for name, source, *_ in [*cases(), *lexical_growth()]}
    for axis in AXES:
        for intrinsic in (False, True):
            label = axis + ('Builtin' if intrinsic else 'Named')
            yield label, with_axis(BASE, axis, intrinsic), live, 0
            yield label+'Grouped', with_axis(controls['Grouped'], axis, intrinsic), '17 9 17', 0
        for moved in ('Move32', 'Move64', 'LexicalCounts'):
            yield axis+moved, with_axis(controls[moved], axis), live, 1
        yield axis+'Rows', with_axis(ROWS, axis), '41', 0
    for axis, given in [('UInt32', 'UInt8'), ('UInt64', 'UInt8'), ('UInt64', 'UInt32')]:
        source = with_axis(BASE, axis).replace('0:'+axis, '0:'+given)
        yield given+'Into'+axis, source, live, 0
    for kind in ('UInt8', 'UInt32'):
        for case in ('Counts', 'Move32', 'Move64', 'LexicalCounts'):
            yield 'Element'+kind+case, narrow(controls[case], kind), live, int(case != 'Counts')


def invalid_coordinates():
    cells = (HERE / 'Cells.cod').read_text()
    update = 'proc update(x:UInt8 in O) -> void forall [owner O] { x <- 41:UInt8 }\n'
    yield 'PackedArgument', cells.replace('proc demo', update+'proc demo').replace(
        'chosen <- 41:UInt8', 'update(chosen)'), 'update(chosen)'
    yield 'PackedRebind', cells.replace('    chosen <- 41:UInt8', '    val other <- 1:UInt8\n    chosen = other'), 'chosen = other'
    for axis in AXES:
        for intrinsic in (False, True):
            name = axis + ('Builtin' if intrinsic else 'Named')
            yield name+'ReadOnly', with_axis(BASE.replace('ref counts =', 'ref counts:const Counts =').replace(
                WRITE+'\n', ''), axis, intrinsic), 'cell <-'
        rows = with_axis(ROWS, axis).replace('1:'+axis, '1:UInt64')
        yield axis+'Case', rows.replace('    rows[i] <- make Present { n <- 41 }\n', ''), 'case rows[i]'
        yield axis+'Write', rows[:rows.index('    case')] + '}\ntest();\n', 'rows[i] <-'
        yield axis+'Read', with_axis(BASE, axis).replace('0:'+axis, '0:UInt64'), 'ref cell ='
    yield 'Foreign', 'type Other =: UInt32;\n' + with_axis(BASE, 'Axis32').replace('0:Axis32', '0:Other'), 'ref cell ='
    yield 'Bare', with_axis(BASE, 'Axis64').replace('val i <- 0:Axis64', '').replace('counts[i]', 'counts[0]'), 'ref cell ='
    yield 'Oversize', with_axis(BASE, 'UInt8').replace('counts[i]', 'counts[256]'), 'ref cell ='


def checked(driver, source, out, expected=None, bad=None):
    for mode, dest in [('--check-declarations', None), ('--emit-c-provider', out),
                       ('--emit-bc', out / 'app.bc'), ('', out / 'app.o'), ('--run', None)]:
        cmd = [driver, *([mode] if mode else []), source, *([dest] if dest else [])]
        r = run(cmd, cwd=source.parent, text=True, capture_output=True, timeout=20)
        if bad:
            assert r.returncode == 1 and not any(out.iterdir()) and not r.stdout, (out.name, r)
            if out.name not in ('DirectWrite', 'Inferred', 'Explicit', 'Strengthen', 'Owner'):
                assert f'__main__.cod:{bad}:' in r.stderr and ': error:' in r.stderr, (out.name, r)
                if out.name.endswith('ReadOnly'):
                    assert 'A writable place is required' in r.stderr, (out.name, r)
                continue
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
    verify_cases(driver, [*cases(), *lexical_growth(), *coordinates(seed), *byte_cells(seed)], [*rejected(), *invalid_coordinates()])


def verify_cases(driver, valid, invalid, *, link_object=False):
    seed = driver.name == 'cod-seed'
    with TemporaryDirectory() as tmp:
        home = Path(tmp)
        (home / '.cod/packages').mkdir(parents=True)
        source = home / '__main__.cod'
        observer = ROOT / 'workloads/level-3/fixity-expressions/observe_move.c'
        run([CLANG, '-DTRACE_MOVES', '-c', observer, '-o', 'move.o'], cwd=tmp, check=True)
        for name, text, expected, moves in valid:
            if seed and name == 'IndexedValue':  # Instance ([]) is outside trusted translation.
                continue
            out = home / name
            out.mkdir()
            source.write_text(text)
            if seed:
                run([driver, '--translate', source, '--emit-bc', out / 'app.bc'], cwd=tmp, check=True)
            else:
                checked(driver, source, out, expected)
            for image in (['app.bc', 'app.o'] if link_object and not seed else ['app.bc']):
                run([CLANG, '-O1', out / image, RUNTIME, '-Wl,--wrap=mremap', 'move.o',
                     '-o', 'app'], cwd=tmp, check=True)
                r = run([home / 'app'], cwd=tmp, capture_output=True, text=True, timeout=20)
                assert r.returncode == 0 and r.stdout.split() == expected.split(), (name, image, r)
                assert r.stderr.splitlines() == ['large move'] * moves, (name, image, r)
            print(name, expected, 'moves', moves)
        if not seed:
            for name, text, site in invalid:
                out = home / name
                out.mkdir()
                source.write_text(text)
                line = text.count('\n', 0, text.index(site)) + 1
                checked(driver, source, out, bad=line)
                print(name, 'rejected at', line)


if __name__ == '__main__':
    for tool in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        verify(Path(tool).resolve())
