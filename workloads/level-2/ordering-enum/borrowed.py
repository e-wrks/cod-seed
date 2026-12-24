"""Exercise the same enum domain from its definition, a selection and a re-export."""
from pathlib import Path
import sys
from subprocess import run
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CLANG = ROOT/'.deps/llvm/bin/clang'
RUNTIME = ROOT/'build/lib/libcod-runtime.a'
HEAD = "default UInt64\nusing symbol \"std:io\" @print\n"

TONE = 'enum Tone:UInt8 { Quiet = 1, Soft = Quiet, Loud = 2 }\n'
ARMS = 'Soft -> 41 Loud -> 59'
DEMO = '''proc demo() -> void {
    const ref t = Quiet:Tone
    val n <- case t of { Soft -> 41 Loud -> 59 }
    behave @print(n)
}
'''


def arrangements(name, declaration):
    yield 'Beside', {}, declaration
    select = f'using "./Types.cod" {name} {{..}};\n'
    files = {'Types.cod': 'export '+declaration}
    yield 'Direct', files, select
    yield 'Relay', {**files, 'Relay.cod': select+f'export {name};\n'}, select.replace('Types', 'Relay')


def clients():
    delivery = (HERE.parents[1]/'level-1/enum-case.cod').read_text()
    declaration = delivery[delivery.index('enum Delivery'):delivery.index('}\n')+1]
    for route, files, use in arrangements('Delivery', declaration):
        code = delivery.replace(declaration, use)
        yield route+'Live', files, code, '22 11'
        yield route+'Grouped', files, code.replace('case state', 'case (state)', 1), '22 22'

    for route, files, use in arrangements('Tone', TONE):
        prefix = HEAD+use
        if files:
            # Two procedures in one program use the very same Tone.
            pair = {**files, 'Types.cod': HEAD+files['Types.cod']+'export '+DEMO.replace('demo', 'before')}
            text = HEAD+'using "./Types.cod" before;\n'+use+DEMO+'before();\ndemo();\n'
            yield route+'Both', pair, text, '41 41'
            # The type supplies its pattern domain even without member imports.
            typed = DEMO.replace('const ref t = Quiet:Tone', 'val t <- 1:Tone')
            yield route+'TypeOnly', files, HEAD+use.replace(' {..}', '')+typed+'demo();\n', '41'
        text = prefix+DEMO+'demo();\n'
        yield route+'Borrow', files, text, '41'
        if not files:
            present = text.replace('const ref t =', 'ptr t:Tone =').replace(ARMS, 'null -> 91 '+ARMS)
            yield route+'Present', files, present, '41'
        scan = text.replace(ARMS, 'Quiet -> { fallthrough } '+ARMS)
        yield route+'Scan', files, scan, '41'
        yield route+'OnlyScan', files, scan.replace('Soft -> 41 ', ''), None
        yield route+'Decline', files, text.replace('Loud ->', 'Loud | false ->'), None
        yield route+'Wildcard', files, text.replace(ARMS, '_ -> 41'), '41'
        for name, expr in [
                ('Literal', '1:Tone'), ('Group', '(1):Tone'), ('Wide', '(1:UInt64):Tone'),
                ('Case', 'case true of { true -> Quiet:Tone false -> Loud:Tone }'),
                ('Try', 'try { Quiet:Tone } finally { {} }'), ('Scope', '{{ Quiet:Tone }}'),
                ('If', 'if (true) { Quiet:Tone } else { Loud:Tone }')]:
            yield route+name, files, text.replace('const ref t = Quiet:Tone', 'val t <- '+expr), '41'

        yield route+'Aliases', files, text.replace('Loud ->', 'Quiet ->'), None
        yield route+'Missing', files, text.replace('Soft ->', 'Unknown ->'), None
        yield route+'Guard', files, text.replace('Soft ->', 'Soft | 3:UInt64 ->'), None
        yield route+'Unfitted', files, text.replace('Quiet:Tone', '257:Tone'), None
        yield route+'Foreign', files, prefix+'''enum Other:UInt8 { Light = 1, Heavy = 2 }
func wrong() -> Other { return Quiet:Tone }
''', None
        # Nothing calls this body or requests a value from it.
        unused = use+'''proc unused(t:const Tone in O) -> UInt64 forall[const owner O] {
    return case t of { Soft -> 41:UInt64 Loud -> 59:UInt64 }
}
'''
        # Give the linker an independent entry while keeping unused uncalled.
        command = HEAD+unused+'behave @print(91:UInt64);\n'
        yield route+'Unused', files, command, '91'
        yield route+'UnusedWildcard', files, command.replace('Soft -> 41:UInt64 Loud -> 59:UInt64', '_ -> 41:UInt64'), '91'
        yield route+'WildcardGuard', files, unused.replace('Soft -> 41:UInt64 Loud -> 59:UInt64', '_ | 3:UInt64 -> 41:UInt64'), None
        yield route+'UnusedAliases', files, unused.replace('Loud ->', 'Quiet ->'), None
        yield route+'UnusedMissing', files, unused.replace('Soft ->', 'Unknown ->'), None


def rejection(name):
    # Wrong result recovery currently also reports incomplete diagnostic coverage.
    if name.endswith('Foreign'):
        return 8, 'required return type'
    if name.endswith(('Aliases', 'Decline', 'OnlyScan')):
        return 1, 'value case may finish without a result'
    if name.endswith('Missing'):
        return 1, 'no such member in the enum'
    if name.endswith('Guard'):
        return 1, 'condition must have type bool'
    if name.endswith('Unfitted'):
        return 1, 'no such member of the asserted enum type'
    raise AssertionError(name)


def verify(driver, home, name, expected):
    seed = driver.name == 'cod-seed'
    src = home/'__main__.cod'
    bc, obj, provider = home/'demo.bc', home/'demo.o', home/'provider'
    provider.mkdir()
    if seed:
        run([driver, '--translate', src, '--emit-bc', bc], cwd=home, check=True)
    else:
        for args in (['--check-declarations', src], ['--emit-c-provider', src, provider],
                     ['--emit-bc', src, bc], [src, obj], ['--run', src]):
            result = run([driver, *args], cwd=home, text=True, capture_output=True, timeout=20)
            if expected is None:
                status, message = rejection(name)
                assert result.returncode == status and message in result.stderr, (name, result)
                assert '__main__.cod:' in result.stderr and not result.stdout, (name, result)
                assert not (bc.exists() or obj.exists() or any(provider.iterdir())), name
            else:
                assert result.returncode == 0 and not result.stderr, (name, result)
                assert result.stdout.split() == (expected.split() if args[0] == '--run' else []), (name, result)
        if expected is None:
            return
    for artifact in ([bc] if seed else [bc, obj]):
        run([CLANG, '-O1', artifact, RUNTIME, '-o', 'demo'], cwd=home, check=True)
        result = run(['./demo'], cwd=home, text=True, capture_output=True, timeout=10)
        assert result.returncode == 0 and not result.stderr and result.stdout.split() == expected.split(), (name, result)


if __name__ == '__main__':
    tool = Path(sys.argv[1]).resolve()
    for label, modules, main, trace in clients():
        if tool.name == 'cod-seed' and trace is None:
            continue
        with TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder/'.cod/packages').mkdir(parents=True)
            for filename, code in {**modules, '__main__.cod': main}.items():
                (folder/filename).write_text(code)
            verify(tool, folder, label, trace)
            print(label, trace if trace is not None else 'refused')
