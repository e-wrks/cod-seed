"""Check construction at a payload and at the selected reader's argument."""
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CLANG = ROOT/'.deps/llvm/bin/clang'
RUNTIME = ROOT/'build/lib/libcod-runtime.a'
READER = (HERE/'Reader.cod').read_text()
NESTED = (HERE/'Nested.cod').read_text()
HEAD = 'default UInt64\nusing symbol "std:io" @print\n'
SLOT = 'make Slot { site <- 41:UInt64 }'
INNER = 'make Controller { node <- 1:UInt64 }'


def arrangements(code):
    declaration, reader = code[len(HEAD):code.index('proc demo')].split('\n', 1)
    types = 'default UInt64\nexport '+declaration+'\n'
    selected = 'using "./Types.cod" Source { Slot, Blank };\n'
    both = selected+'using "./Types.cod" read;\nusing "./Relay.cod" read as relay;\n'
    files = {'Types.cod': types+'export '+reader,
             'Relay.cod': 'using "./Types.cod" read;\nexport read;\n'}
    return (
        ('Beside', {}, declaration+'\n'+reader, 'read'),
        ('Selected', {'Types.cod': types}, selected+reader, 'read'),
        ('Direct', files, both, 'read'),
        ('Relay', files, both, 'relay'))


def readers():
    for three in (False, True):
        code = READER
        if three:
            code = code.replace('read(a:', 'read(left:const Source in L, middle:const Source in M, a:')
            code = code.replace('[const owner O]', '[const owner L, const owner M, const owner O]')
        name = 'Three' if three else 'One'
        for tag, imports, defs, call in arrangements(code):
            for variant, actual, output in [('Fresh', SLOT, '41'), ('Bare', 'make Blank', '91'),
                                             ('Braces', 'make Blank {}', '91'), ('Named', 'held', '41')]:
                setup = 'const ref held = '+SLOT+'; ' if variant == 'Named' else ''
                if three:
                    actual = ('held, held, ' if setup else 'make Blank, make Blank {}, ')+actual
                body = 'proc demo() -> void {\n    '+setup+'behave @print('+call+'('+actual+'))\n}\ndemo();\n'
                yield name+tag+variant, imports, HEAD+defs+body, output
            if three:
                body = 'proc demo() -> void {\n    const ref held = '+SLOT+';\n'
                body += '    behave @print('+call+'(held, held, '+SLOT+'))\n}\ndemo();\n'
                yield name+tag+'Mixed', imports, HEAD+defs+body, '41'
                continue
            body = 'proc demo() -> void {\n    behave @print('+call+'('+SLOT+'))\n}\ndemo();\n'
            foreign = 'data Foreign = Other { site:UInt64 } | Empty {};\n'
            yield tag+'Foreign', imports, HEAD+defs+foreign+body.replace('make Slot', 'make Other'), None
            yield tag+'BadLabel', imports, HEAD+defs+body.replace('site <-', 'missing <-'), None
            yield tag+'BadType', imports, HEAD+defs+body.replace('41:UInt64', 'false'), None
            yield tag+'Hidden', imports, HEAD+defs+body.replace('    behave', '    val Slot <- 1:UInt64;\n    behave'), None
            if tag in ('Beside', 'Selected'):
                overload = 'func read(m:UInt64) -> UInt64 { return 83:UInt64 }\n'
                yield tag+'Overload', imports, HEAD+defs+overload+body, None
            tags = 'func tag(n:UInt8) -> UInt64 { 1:UInt64 }\nfunc tag(n:UInt64) -> UInt64 { 2:UInt64 }\n'
            tagged = body.replace('@print('+call+'('+SLOT+'))', '@print(tag('+call+'('+SLOT+')))')
            yield tag+'Tagged', imports, HEAD+defs+tags+tagged, '2'
            if tag == 'Direct':
                both_calls = body.replace('    behave', '    behave @print(relay(make Blank));\n    behave')
                yield 'SameReader', imports, HEAD+defs+both_calls, '91 41'
                swapped = defs.replace(' read;', ' read as relay;').replace('"./Relay.cod" read as relay;', '"./Relay.cod" read;')
                yield 'Alias', imports, HEAD+swapped+body, '41'


def writable():
    change = 'proc change(a:Source in O) -> void forall[owner O] { (a <- '+SLOT+'):void }\n'
    initial = 'make Slot { site <- 17:UInt64 }'
    decl = READER[:READER.index('proc demo')]+change
    body = 'proc demo() -> void {\n    const ref a = '+initial+';\n    change(a); behave @print(read(a))\n}\ndemo();\n'
    yield 'WriteNamed', {}, decl+body, '41'
    yield 'WriteFresh', {}, decl+body.replace('change(a)', 'change('+initial+')'), None


def nested():
    owner = NESTED.splitlines()[2]
    selected = 'using "./Here.cod" Owner { Word, Controller };'
    for tag, files, code in [('Beside', {}, NESTED),
                             ('Selected', {'Here.cod': 'export '+owner+'\n'}, NESTED.replace(owner, selected))]:
        yield tag+'Nested', files, code, '41'
        named = code.replace(INNER, 'chosen').replace('    (a <-', '    const ref chosen = '+INNER+';\n    (a <-')
        yield tag+'Named', files, named, '41'
        for name, replacement in [('Missing', 'make Unknown { node <- 1:UInt64 }'),
                                  ('Label', INNER.replace('node', 'bad')),
                                  ('Type', INNER.replace('1:UInt64', 'false')),
                                  ('WrongSum', INNER.replace('Controller', 'Other'))]:
            text = code.replace(INNER, replacement)
            if name == 'WrongSum':
                text = text.replace('data Source', 'data Foreign = Other { node:UInt64 } | None {};\ndata Source')
            yield tag+name, files, text, None
        yield tag+'Shadow', files, code.replace('    (a <-', '    val Controller <- 7:UInt64;\n    (a <-'), None
        yield tag+'Readonly', files, code.replace('ref a =', 'ref a:const Source ='), None


def clients():
    yield 'Token', {}, (HERE/'Token.cod').read_text(), '41 11 19'
    yield from readers()
    yield from nested()
    yield from writable()
    entry = (HERE/'__main__.cod').read_text()
    owner = (HERE/'Here.cod').read_text()
    direct = (HERE/'Scoped.cod').read_text()
    named = direct
    for arm, local in [('CapturedRegionController', 'controller'), ('CapturedOwnerWord', 'word')]:
        value = 'make '+arm+' { owner_site <- owner_site }'
        target = '(captures[count].source <- make SupplierOwner { storage <- '
        named = named.replace(target+value, 'const ref '+local+' = '+value+';\n        '+target+local)
    for kind, code in [('Direct', direct), ('Named', named)]:
        yield 'Scoped'+kind, {'Here.cod': owner, 'Scoped.cod': code}, entry, '17 41 59'


def refusal(name):
    for suffixes, reason in [
            (('Foreign', 'WrongSum'), 'construction does not match the receiving type'),
            (('Label',), 'no such initializer field'),
            (('Type',), 'operand checking failed (code 2)'),
            (('Hidden', 'Shadow', 'Missing'), 'name binding failed'),
            (('Readonly',), 'A writable place is required'),
            (('WriteFresh', 'Overload'), 'inline bits construction is outside the supported compiler profile')]:
        if name.endswith(suffixes):
            return reason
    raise AssertionError(name)


def verify(driver, cases=None, reason=refusal, observed=(), inspect=None):
    seed = driver.name == 'cod-seed'
    with TemporaryDirectory() as tmp:
        if observed:
            observer = ROOT/'workloads/level-3/fixity-expressions/observe_move.c'
            wrapper = Path(tmp)/'observer.o'
            run([CLANG, '-DTRACE_MOVES', '-c', observer, '-o', wrapper], check=True)
        for name, files, source, expected in (clients() if cases is None else cases):
            if seed and expected is None:
                continue
            home = Path(tmp)/name
            (home/'.cod/packages').mkdir(parents=True)
            for filename, text in files.items():
                (home/filename).write_text(text)
            src = home/'__main__.cod'
            src.write_text(source)
            bc, obj, provider = home/'a.bc', home/'a.o', home/'provider'
            provider.mkdir()
            if seed:
                run([driver, '--translate', src, '--emit-bc', bc], cwd=home, check=True)
            else:
                for args in (['--check-declarations', src], ['--emit-c-provider', src, provider],
                             ['--emit-bc', src, bc], [src, obj], ['--run', src]):
                    result = run([driver, *args], cwd=home, capture_output=True, text=True, timeout=20)
                    if expected is None:
                        assert result.returncode == 1 and '__main__.cod:' in result.stderr, (name, result)
                        assert reason(name) in result.stderr, (name, result)
                        assert not (result.stdout or bc.exists() or obj.exists() or any(provider.iterdir()))
                    else:
                        assert result.returncode == 0 and not result.stderr, (name, result)
                        assert result.stdout.split() == (expected.split() if args[0] == '--run' else []), (name, result)
                if expected is None:
                    print(name, 'refused')
                    continue
            if inspect:
                inspect(name, bc, seed)
            for path in ([bc] if seed else [bc, obj]):
                run([CLANG, '-O1', path, RUNTIME, '-o', 'app'], cwd=home, check=True)
                result = run(['./app'], cwd=home, text=True, capture_output=True, timeout=10)
                assert result.returncode == 0 and not result.stderr and result.stdout.split() == expected.split(), (name, result)
                if name in observed:
                    run([CLANG, '-O1', path, RUNTIME, wrapper, '-Wl,--wrap=mremap', '-o', 'app'], cwd=home, check=True)
                    result = run(['./app'], cwd=home, text=True, capture_output=True, timeout=10)
                    assert result.returncode == 0 and result.stdout.split() == expected.split(), (name, result)
                    assert result.stderr.splitlines() == ['large move'] * observed[name], (name, result)
            print(name, expected, *(['moves', observed[name]] if name in observed else []))


if __name__ == '__main__':
    verify(Path(sys.argv[1]).resolve())
