"""CoD v0.8.3. Copy from a checked place after selecting the indexed destination."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

ROOT = Path(__file__).resolve().parents[3]
HEAD = 'default UInt64\nusing symbol "std:io" @print\n'
ROW = 'data Row { value:UInt64 }\n'
ROWS = 'array Rows[UInt64]:Row;\n'
INIT = '    ref rows = make Rows(2:UInt64, make Row { value <- 17:UInt64 });\n'
PRIOR = '    const ref prior = make Row { value <- 41:UInt64 };\n'
COPY = '    (rows[0] <- prior):void\n'
READ = '    behave @print(rows[0].value)\n'
BODY = INIT + PRIOR + COPY + READ
PROJECT = ['--project-git-url', 'https://example.org/store', '--project-stable-branch', 'stable']


def demo(body):
    return 'proc demo() -> void {\n' + body + '}\ndemo();\n'


def clients():
    types = 'export ' + ROW + 'export ' + ROWS
    relay = 'using "./Types.cod" { Row, Rows };\nexport Row;\nexport Rows;\n'
    for route in ('Types', 'Relay'):
        files = {'Types.cod': HEAD + types + 'export ' + demo(BODY).replace('demo()', 'before()').split('before();')[0],
                 'Relay.cod': relay}
        use = 'using "./Types.cod" before;\nusing "./' + route + '.cod" { Row, Rows };\n'
        yield route + 'Both', files, HEAD + use + demo(BODY).replace('demo();', 'before();\ndemo();'), '41 41'
    for route in ('Beside', 'Types', 'Relay', 'Element'):
        files = {'Types.cod': types, 'Relay.cod': relay}
        use = f'using "./{route}.cod" {{ Row, Rows }};\n'
        if route == 'Beside':
            use = ROW + ROWS
        if route == 'Element':
            use = 'using "./Types.cod" Row;\n' + ROWS
        entry = HEAD + use
        yield route + 'Named', files, entry + demo(BODY), '41'
        yield route + 'Readonly', files, entry + demo(BODY.replace('ref rows', 'const ref rows:const Rows')), None
        yield route + 'Formal', files, entry + '''proc copy(rows:Rows in R, prior:const Row in P) -> void forall[owner R, const owner P] {
''' + COPY + '}\n' + demo(INIT + PRIOR + '    copy(rows, prior)\n' + READ), '41'
        saved = INIT + '''    rows[1].value <- 41:UInt64
    const ref prior = rows[1];
''' + COPY + '    rows[1].value <- 73:UInt64\n' + READ + '    behave @print(rows[1].value)\n'
        yield route + 'Saved', files, entry + demo(saved), '41 73'
        axis = ROWS.replace('UInt64', 'UInt32')
        yield route + 'Axis', {k: v.replace(ROWS, axis) for k, v in files.items()}, entry.replace(
            ROWS, axis) + demo(BODY.replace('2:UInt64', '2:UInt32').replace('[0]', '[0:UInt32]')), '41'
        growth = 'const ref g = make Growth(1048576:UInt64, 7:UInt8); assert g[0] == 7:UInt8; '
        def index(tail):
            return '{ behave @print(71:UInt64); ' + tail + ' }'
        moving = entry + 'array Growth[UInt64]:UInt8\n'
        move = index(growth + 'prior.value <- 59:UInt64; 0:UInt64')
        yield route + 'Move', files, moving + demo(BODY.replace('rows[0] <-', f'rows[{move}] <-')), '71 59'
        reached = saved.replace('prior = rows[1]', 'prior = rows[{ behave @print(72:UInt64); 1:UInt64 }]').replace(
            'rows[0] <-', 'rows[' + index(growth + '0:UInt64') + '] <-')
        yield route + 'SavedMove', files, moving + demo(reached), '72 71 41 73'
        prior = 'make Row { value <- { behave @print(78:UInt64); 41:UInt64 } }'
        fresh = COPY.replace('prior', prior)
        yield route + 'Fresh', files, moving + demo(INIT + fresh.replace('[0]', '[' + index(growth + '0:UInt64') + ']') + READ), '71 78 41'
        bad = fresh.replace('[0]', '[' + index('2:UInt64') + ']')
        trap = '    try {\n' + bad + '    } catch (e:const IndexOutOfBoundsError) { behave @print(81:UInt64) };\n'
        yield route + 'Bounds', files, entry + 'using "std:exceptions" IndexOutOfBoundsError\n' + demo(INIT + trap + READ), '71 81 17'
        fields = '''    ref rows = make Rows(2:UInt64, make Row { first <- 7:UInt8; value <- 17:UInt32; last <- 23:UInt8 })
    const ref prior = make Row { first <- 9:UInt8; value <- 41:UInt32; last <- 19:UInt8 };
''' + COPY + '    prior.value <- 73:UInt32\n'
        for i in (0, 1):
            for field in ('first', 'value', 'last'):
                fields += f'    behave @print(rows[{i}].{field}:UInt64)\n'
        narrow = 'data Row { first:UInt8, value:UInt32, last:UInt8 }\n'
        yield route + 'Neighbors', {k: v.replace(ROW, narrow) for k, v in files.items()}, entry.replace(ROW, narrow) + demo(fields), '9 41 19 7 17 23'
    for source in ('Types', 'Twin'):
        prefix = 'Alias' if source == 'Types' else 'Distinct'
        files = {'Types.cod': types, 'Twin.cod': types,
                 'Relay.cod': f'using "./{source}.cod" Row as Original;\nexport Original;\n'}
        entry = HEAD + 'using "./Types.cod" { Row, Rows };\nusing "./Relay.cod" Original as Prior;\n'
        named = BODY.replace('prior = make Row', 'prior = make Prior')
        expected = '41' if source == 'Types' else None
        yield prefix + 'Named', files, entry + demo(named), expected
        yield prefix + 'Reader', files, entry + 'func readValue(x:const Prior in O) -> UInt64 forall[const owner O] { return x.value }\n' + demo(named.replace('rows[0].value', 'readValue(rows[0])')), expected
        yield prefix + 'Fresh', files, entry + demo(INIT + COPY.replace('prior', 'make Prior { value <- 41:UInt64 }') + READ), expected
        other = '    ref other = make Others(2:UInt64, make Prior { value <- 41:UInt64 });\n'
        yield prefix + 'Indexed', files, entry + 'array Others[UInt64]:Prior;\n' + demo(INIT + other + COPY.replace('prior', 'other[1]') + READ), expected


def verify(driver, folder, name, expected, project):
    src = folder / '__main__.cod'
    bc, obj, provider = folder/'test.bc', folder/'test.o', folder/'provider'
    provider.mkdir()
    seed = driver.name == 'cod-seed'
    if seed:
        run([driver, *project, '--translate', src, '--emit-bc', bc], cwd=folder, check=True)
    else:
        for args in (['--check-declarations', src], ['--emit-c-provider', src, provider],
                     ['--emit-bc', src, bc], [src, obj], ['--run', src]):
            r = run([driver, *project, *args], cwd=folder, text=True, capture_output=True, timeout=30)
            if expected is None:
                assert r.returncode in (1, 2, 8) and '__main__.cod:' in r.stderr and not r.stdout, (name, r)
                assert not (bc.exists() or obj.exists() or any(provider.iterdir())), name
                if name.endswith('Readonly'):
                    assert 'writable place' in r.stderr, (name, r)
                continue
            assert r.returncode == 0 and not r.stderr, (name, r)
            assert r.stdout.split() == (expected.split() if args[0] == '--run' else []), (name, r)
        if expected is None:
            return
    observe = name.endswith('Move')
    extra = ['-DTRACE_MOVES', ROOT/'workloads/level-3/fixity-expressions/observe_move.c',
             '-Wl,--wrap=mremap'] if observe else []
    for artifact in ([bc] if seed else [bc, obj]):
        run([ROOT/'build/bin/clang', '-O1', artifact, ROOT/'build/lib/libcod-runtime.a',
             *extra, '-o', 'demo'], cwd=folder, check=True)
        result = run(['./demo'], cwd=folder, text=True, capture_output=True, timeout=10)
        assert result.returncode == 0 and result.stdout.split() == expected.split(), (name, result)
        assert result.stderr == ('large move\n' if observe and not seed else ''), (name, result)


if __name__ == '__main__':
    tool = Path(sys.argv[1]).resolve()
    for label, modules, main, trace in clients():
        if tool.name == 'cod-seed' and trace is None:
            continue
        for package in ([], PROJECT):
            with TemporaryDirectory() as tmp:
                home = Path(tmp)
                (home/'.cod/packages').mkdir(parents=True)
                for filename, code in {**modules, '__main__.cod': main}.items():
                    (home/filename).write_text(code)
                verify(tool, home, label, trace, package)
        print(label, trace if trace is not None else 'refused')
