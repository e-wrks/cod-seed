"""Keep the supplying slot and the owner of its target through local entry."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

from regional import HERE, verify

LEXICAL = (HERE / 'Lexical.cod').read_text()
STEP = 'proc symbol @step() -> UInt64;'
CALL = 'behave @print(behave @step())'
IMPORT = 'using "./Invoke.cod" invoke;\n'
LOCAL = 'proc invoke(here body() -> void) -> void { body(); body() }\n'


def placements(name, client, expected):
    yield name, client, expected, 1
    for width in (32, 64):
        region = client.replace('array Growth', 'region Store {}\narray Growth').replace(
            '    val rank <- 17:UInt64\n    val first <- 29:UInt64',
            f'    own region r:Store <- make region({width}:UInt64 -> ptr_bits) {{}}\n'
            '    const ref rank = make UInt64 in r { 17:UInt64 }\n'
            '    const ref first = make UInt64 in r { 29:UInt64 }')
        yield name+str(width), region, expected, 1


def handlers(seed):
    read = 'func read(n:const UInt64 in A) -> UInt64 ∀[const owner A] { return n }'
    for name, expr, expected in (
        ('Direct', 'saved', [17, 41]),
        ('Helper', 'read(saved)', [17, 41]),
        ('Mixed', 'read(saved) + saved', [34, 82]),
        ('Live', 'output * 100:UInt64 + saved', [1717, 5941]),
        ('Both', 'read(output) * 100:UInt64 + read(saved)', [1717, 5941]),
    ):
        if seed and name in ('Live', 'Both'):
            continue  # The seed admits only fixed scalar reference captures here.
        client = (LEXICAL.replace('proc update', STEP+'\n'+read+'\nproc update')
                  .replace('    output = spare', '    effect proc @step() -> UInt64 { return '+expr+' };\n'
                           '    '+CALL+'\n    output = spare')
                  .replace('behave @print(output)', CALL))
        trace = expected+[41, 41, 59]
        yield from placements(name, client, trace)
        if name == 'Direct':
            yield 'Small', client.replace('1048576', '2').replace('1048575', '1'), trace, 0
            explicit = (client.replace(STEP, 'proc symbol @step(UInt64) -> UInt64;')
                        .replace('effect proc @step()', 'effect proc @step(i:UInt64)')
                        .replace('return saved', 'return saved + i')
                        .replace('behave @step()', 'behave @step(2:UInt64)'))
            yield 'Parameter', explicit, [19, 43, 41, 41, 59], 1

    live = (LEXICAL.replace('proc update', LOCAL+'proc update').replace('    output = spare\n', '')
            .replace('    output <- 59', '    spare <- 59').replace('    behave @print(output)', '''    invoke() {{
        behave @print(output)
        behave @print(saved);
        (output = spare):void
    }}
    behave @print(output)'''))
    yield from placements('Reentry', live, [41, 41, 59, 41, 59, 41, 41, 59])


def locals_and_fields(seed):
    for kind in ('UInt8', 'UInt32', 'UInt64'):
        for target in (('alias',) if seed else ('n', 'alias')):
            client = f'''using symbol "std:io" @print
{STEP}
proc demo() -> void {{
    val n <- 41:{kind}
    const ref alias = n
    effect proc @step() -> UInt64 {{ return {target}:UInt64 }};
    n <- 59:{kind}
    {CALL}
}}
demo();
'''
            yield kind+target, client, [59], 0
            if target == 'alias' and kind == 'UInt64':
                branch = client.replace('    const ref alias', '    if (true) {\n    const ref alias').replace(
                    '\n}\ndemo', '\n    }\n}\ndemo')
                yield 'Branch', branch, [59], 0
    text = (HERE.parent / 'array-element-loan/SavedField.cod').read_text()
    for layout in ('C', 'CoD'):
        kind = 'UInt8' if layout == 'C' else 'UInt32'
        source = text[:text.index('    behave @print(alias')].replace('UInt32',kind).replace('Commands(3,', 'Commands(8,')
        if layout == 'C':
            source = source.replace('data Cell', 'data "C" Cell')
        start = source[:source.index('    ref chosen')]
        end = source[source.index('    const ref more'):]
        field = f'    const ref selected:const {kind} = rows[1].item\n'
        done = '}\ndemo();\n'
        handler = '    effect proc @step() -> UInt64 { return selected:UInt64 };\n'
        client = start.replace('proc demo', STEP+'\nproc demo')+field+handler+end+'    '+CALL+'\n'+done
        yield layout+'Handler', client, [59], int(not seed)
        sibling = '    val z <- 11:UInt64\n    const ref u = z\n'
        for label, read, value in [('Size', 'rows.size', 8), ('Item', 'rows[1].item:UInt64', 59)]:
            first = 'behave @print('+read+')'
            other = 'behave @print(u)'
            for variant, setup, body, trace in [
                ('Only', field, first, [value]),
                ('Both', field, first+' behave @print(selected:UInt64)', [value, 59]),
                ('Sibling', sibling, first, [value]),
                ('Alongside', sibling, first+' '+other, [value, 11]),
                ('Before', sibling, other+' '+first, [11, value]),
                ('Nested', sibling, other+' invoke() {{ '+first+' }}', [11, value]),
                ('Inner', sibling, 'invoke() {{ '+first+' '+other+' }}', [value, 11]),
            ]:
                if seed and variant in ('Nested', 'Inner'):
                    continue  # A second supplied body is outside seed translation.
                client = IMPORT+start+setup+end+'    invoke() {{ '+body+' }}\n'+done
                yield layout+label+variant, client, trace, int(not seed)


def cases(seed):
    yield 'Guard', (HERE/'Guard.cod').read_text(), [17], 0
    # Two entries install distinct supplying slots. The nested one runs
    # before the outer handler is restored.
    nested = """using symbol "std:io" @print
proc symbol @step() -> UInt64;
array Growth[UInt64]:UInt8
proc walk(n:UInt64 in R, other:UInt64 in R, again:bool) -> void forall [owner R] {
    const ref saved:UInt64 in R = n
    effect proc @step() -> UInt64 { return saved };
    behave @print(behave @step())
    if (again) { walk(other, n, false) } else {
        const ref growth = make Growth(1048576:UInt64, 7:UInt8) in R
        assert growth[1048575:UInt64] == 7:UInt8
    }
    behave @print(behave @step())
}
proc demo() -> void {
    val rank <- 17:UInt64
    val first <- 29:UInt64
    walk(rank, first, true)
}
demo();
"""
    yield 'Restore', nested, [17, 29, 29, 17], int(not seed)
    yield from handlers(seed)
    yield from locals_and_fields(seed)


def refusals(tool):
    guard = (HERE/'Guard.cod').read_text()
    outside = guard.replace('        invoke() {{ show(prior) }}\n    }', '    }\n    invoke() {{ show(prior) }}')
    readonly = guard.replace('ref prior =', 'ref prior:const UInt64 =').replace('show(prior)', '(prior <- 61:UInt64):void')
    scoped = next(text for name, text, *_ in locals_and_fields(False) if name == 'UInt64alias')
    scoped = scoped.replace('ref alias =', 'ref alias:const UInt64 =').replace('return alias', '(alias <- 61:UInt64):void; return alias')
    with TemporaryDirectory() as tmp:
        home = Path(tmp)
        (home/'.cod/packages').mkdir(parents=True)
        (home/'Invoke.cod').write_bytes((HERE/'Invoke.cod').read_bytes())
        source = home/'__main__.cod'
        product = home/'client.bc'
        for tag, client in [('HereReadOnly', readonly), ('ScopedReadOnly', scoped), ('Outside', outside)]:
            source.write_text(client)
            reason = 'not established on every path' if tag == 'Outside' else 'A writable place is required'
            for mode in ('--check-declarations', '--emit-bc', '--run'):
                if tag == 'Outside' and mode == '--check-declarations':
                    continue  # The standalone initialization walk is still incomplete.
                command = [tool, mode, source] + ([product] if mode == '--emit-bc' else [])
                result = run(command, cwd=tmp, capture_output=True, text=True, timeout=20)
                assert result.returncode == 1 and reason in result.stderr and '__main__.cod:' in result.stderr, (tag, result)
                assert not product.exists() and not result.stdout
            print(tag, 'refused')


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        tool = Path(path).resolve()
        verify(tool, cases)
        if tool.name != 'cod-seed':
            refusals(tool)
