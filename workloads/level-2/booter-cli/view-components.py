"""CoD v0.8.3 Storage, Lexical records. Read and update independent Cursor slots."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

HEAD = 'default UInt64\nusing symbol "std:io" @print\n'
TYPE = 'view Cursor { val offset:UInt64 }\n'
FACTORY = 'func cursor(n:UInt64) -> Cursor { return { n -> offset } }\n'
READ = 'func read(view it:const Cursor) -> UInt64 { return it.offset }\n'
DEMO = '''proc demo() -> void {
    view one := cursor(17:UInt64)
    view two := cursor(41:UInt64)
    behave @print(read(one))
    behave @print(read(two))
}
demo();
'''


def clients():
    direct = DEMO.replace('read(one)', 'one.offset').replace('read(two)', 'two.offset')
    for route in ('Beside', 'Types', 'Relay', 'Alias'):
        relay = 'using "./Types.cod" Cursor;\nexport Cursor;\n'
        use = f'using "./{route}.cod" Cursor;\n'
        if route == 'Alias':
            relay = 'using "./Types.cod" Cursor as Start;\nexport Start;\n'
            use = 'using "./Relay.cod" Start as Position;\n'

        def client(name, expected, reader=READ, demo=DEMO, shape=TYPE, factory=FACTORY, prefix='', issue=''):
            files = {}
            if route == 'Beside':
                entry = HEAD + prefix + shape + factory
            else:
                files['Types.cod'] = HEAD + prefix + 'export ' + shape + 'export ' + factory
                files['Relay.cod'] = relay
                entry = HEAD + use + 'using "./Types.cod" cursor;\n'
                if route == 'Alias':
                    reader = reader.replace('Cursor', 'Position')
            return route + name, files, entry + reader + demo, expected, issue

        yield client('Read', '17 41')
        yield client('Direct', '17 41', '', direct)
        yield client('Constant', '71 71', READ.replace('it.offset', '71:UInt64'))
        yield client('Unknown', None, READ.replace('it.offset', 'it.missing'), issue='no such field')
        yield client('Mismatch', None, READ.replace('-> UInt64', '-> bool'), issue='code 10')
        write = READ.replace('return', 'it.offset <- 59:UInt64; return')
        mutable = write.replace('const ', '')
        yield client('Readonly', None, write, issue='code 7')
        yield client('Fixed', None, mutable, shape=TYPE.replace('val ', 'const val '), issue='code 7')
        yield client('Write', '59 59 41', mutable, direct.replace('    behave @print(one.offset)',
                     '    behave @print(read(one))\n    behave @print(one.offset)'))
        yield client('Update', '59 41', READ, DEMO.replace('    behave @print(read(one))',
                     '    one.offset <- 59:UInt64; behave @print(read(one))'))
        two = TYPE.replace('val offset', 'val marker:UInt8, val offset')
        ordered = FACTORY.replace('n -> offset', '7:UInt8 -> marker, n -> offset')
        reversed_labels = FACTORY.replace('n -> offset', 'n -> offset, 7:UInt8 -> marker')
        yield client('Second', '17 41', shape=two, factory=ordered)
        yield client('Reversed', '17 41', shape=two, factory=reversed_labels)
        yield client('Marker', '7 7', READ.replace('it.offset', 'it.marker:UInt64'), shape=two, factory=reversed_labels)
        widen = READ.replace('it.offset', 'it.offset:UInt64')
        yield client('Narrow', '17 41', widen, DEMO.replace(':UInt64', ':UInt32'),
                     two.replace(':UInt64', ':UInt32'), ordered.replace(':UInt64', ':UInt32'))
        yield client('Brand', '17 41', widen, DEMO.replace(':UInt64', ':UInt32'),
                     TYPE.replace(':UInt64', ':Offset'), FACTORY.replace(':UInt64', ':UInt32').replace('n ->', 'n:Offset ->'),
                     ('export ' if route != 'Beside' else '') + 'type Offset =: UInt32\n')

    files = {'Types.cod': HEAD + 'export ' + TYPE + 'export ' + FACTORY}
    entry = HEAD + 'using "./Types.cod" cursor;\n'
    yield 'Inferred', files, entry + direct, '17 41', ''
    yield 'Other', {**files, 'Other.cod': 'export ' + TYPE}, entry + 'using "./Other.cod" Cursor;\n' + \
        READ.replace('it.offset', '71:UInt64') + DEMO, None, 'code 2'

    # No invocation here. A provider without a body must still prepare the
    # shape it publishes, including the position of each two-word loan.
    tree = 'export data Tree { ptr next:Tree, atom:UInt64 }\n'
    pair = '''export view Cursor[owner L,owner R] {
    const ref before:const Tree in L, val offset:UInt64, const ref after:const Tree in R
}
'''
    for route in ('Types', 'Relay'):
        entry = HEAD + f'using "./{route}.cod" Cursor;\nusing "./Types.cod" Tree;\n'
        for label, shape in [('Mixed', pair), ('Loans', pair.replace('val offset:UInt64, ', ''))]:
            for mode, helper in [('Only', ''), ('Helper', 'func value() -> UInt64 { return 12:UInt64 }\n')]:
                files = {'Types.cod': HEAD + tree + shape + helper,
                         'Relay.cod': 'using "./Types.cod" Cursor;\nexport Cursor;\n'}
                for field in ['before.atom', 'after.atom'] + (['offset'] if label == 'Mixed' else []):
                    read = 'func read(view it:const Cursor[L,R]) -> UInt64 forall[const owner L,const owner R]' + \
                        ' { return it.' + field + ' }\n'
                    yield route + label + mode + field, files, entry + read + 'behave @print(91:UInt64);\n', '91', ''


def check(driver, home, name, expected, issue):
    seed = driver.name == 'cod-seed'
    src, bc, obj = home/'__main__.cod', home/'cursor.bc', home/'cursor.o'
    provider = home/'provider'
    provider.mkdir()
    if seed:
        run([driver, '--translate', src, '--emit-bc', bc], cwd=home, check=True)
    else:
        for args in (['--check-declarations', src], ['--emit-c-provider', src, provider],
                     ['--emit-bc', src, bc], [src, obj], ['--run', src]):
            result = run([driver, *args], cwd=home, text=True, capture_output=True, timeout=30)
            if expected is None:
                assert result.returncode in (1, 2, 8) and issue in result.stderr and '__main__.cod:' in result.stderr, (name, result)
                assert not (bc.exists() or obj.exists() or any(provider.iterdir()) or result.stdout), (name, result)
                continue
            assert result.returncode == 0 and not result.stderr, (name, result)
            assert result.stdout.split() == (expected.split() if args[0] == '--run' else []), (name, result)
            if args[0] == '--emit-c-provider':
                assert all((provider/f'cod_providers.{suffix}').stat().st_size for suffix in ('h', 'c'))
        if expected is None:
            return
    build = Path(__file__).resolve().parents[3]/'build'
    for artifact in ([bc] if seed else [bc, obj]):
        run([build/'bin/clang', '-O1', artifact, build/'lib/libcod-runtime.a', '-o', 'demo'], cwd=home, check=True)
        result = run(['./demo'], cwd=home, text=True, capture_output=True, timeout=10)
        assert result.returncode == 0 and result.stdout.split() == expected.split() and not result.stderr, (name, result)


if __name__ == '__main__':
    tool = Path(sys.argv[1]).resolve()
    for label, files, source, trace, diagnostic in clients():
        if tool.name == 'cod-seed' and trace is None:
            continue
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            (directory/'.cod/packages').mkdir(parents=True)
            for filename, code in {**files, '__main__.cod':source}.items():
                (directory/filename).write_text(code)
            check(tool, directory, label, trace, diagnostic)
            print(label, trace if trace is not None else 'refused')
