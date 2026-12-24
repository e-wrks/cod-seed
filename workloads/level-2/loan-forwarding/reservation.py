"""Check a fresh scalar whose initializer moves its own region."""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
SOURCE = (HERE/'Reservation.cod').read_text()


def trials():
    for width in (32, 64):
        for kind in ('UInt64', 'UInt8'):
            name = f'{kind}-{width}'
            source = SOURCE if kind == "UInt64" else SOURCE.replace("print(x)", "print(x:UInt64)")
            text = source.replace('32 -> ptr_bits', f'{width} -> ptr_bits')
            text = text.replace('make UInt64 in g', f'make {kind} in g').replace('41:UInt64', f'41:{kind}')
            start = text.index('    const ref x')
            stop = text.index('    behave @print(x')
            grow = text[text.index('            const ref pad'):text.index('            41:')]
            scalar = text[start:stop]
            yield name, text, '41', 1
            yield name+'-small', text.replace('1048576:', '2:').replace('1048575:', '1:'), '41', 0
            simple = scalar.replace(grow, '')
            yield name+'-before', text.replace(scalar, grow + simple), '41', 1
            yield name+'-after', text.replace(scalar, simple + grow), '41', 1
            final = f'    const ref x = make {kind} in g {{ try {{ 41:{kind} }} finally {{\n{grow}    }} }}\n'
            yield name+'-finally', text.replace(scalar, final), '41', 1
            setup = f'    ref x = make {kind} in g {{ 17:{kind} }}\n'
            update = scalar.replace('const ref x =', 'x =')
            yield name+'-rebind', text.replace(scalar, setup+update), '41', 1
            for capacity in (False, True):
                error = 'RegionCapacityExceededError' if capacity else 'AssertionFailedError'
                attempted = update if capacity else update.replace(grow, grow+'            assert pad[0:UInt64] == 8:UInt8;\n')
                attempted = "        (" + attempted.strip() + "):void\n"
                failure = setup + '    try {\n' + attempted + f'    }} catch (err:const {error}) {{ behave @print(91:UInt64) }};\n'
                failed = f'using "std:exceptions" {error}\n' + text.replace(scalar, failure)
                if capacity:
                    failed = failed.replace('ptr_bits)', 'ptr_bits, 4096:UInt64 -> max_backing_size)')
                yield name+'-'+error, failed, '91 17', int(not capacity)
            helper = f'''data Item {{ n:{kind}, }}
proc prepare(a:Item in A) -> {kind} forall[owner A] {{
    behave @print(71:UInt64)
{grow.replace('in g','in A')}    return a.n
}}
'''
            make = f'    ref a = make Item in g {{ n <- 41:{kind} }}\n'
            call = make + f'    const ref x = make {kind} in g {{ prepare(a) }}\n'
            yield name+'-helper', text.replace('proc demo', helper+'proc demo').replace(scalar, call), '71 41', 1
            formal = f'''data Item {{ n:{kind}, }}
proc test(a:Item in A) -> void forall[owner A] {{
{scalar.replace('in g', 'in A')}    behave @print(x:UInt64)
}}
'''
            yield name+'-owner', text.replace('proc demo',formal+'proc demo').replace(
                text[start:text.index('\n}',start)], make+'    test(a)'), '41', 1
            yield name+'-plain', text.replace(scalar, simple), '41', 0
            yield name+'-direct', text.replace(f'make {kind} in g', f'make {kind}'), '41', 1
            yield name+'-fresh', text.replace(f'make {kind} in g', f'make {kind} in g by noreuse'), '41', 1
            writable = text.replace('const ref x', 'ref x').replace(
                '    behave @print(x', f'    x <- 59:{kind}\n    behave @print(x')
            yield name+'-write', writable, '59', 1
            consumed = f'    behave @print(({update.strip()}):UInt64)\n'
            yield name+'-result', text.replace(scalar, setup+consumed), '41 41', 1

            claim = (HERE/'Claim.cod').read_text().replace('32 -> ptr_bits', f'{width} -> ptr_bits')
            for part in ['n:UInt64', 'raw ptr UInt64', 'pool.free:UInt64', '19:UInt64', 'make UInt64', '41:UInt64']:
                claim = claim.replace(part, part.replace('UInt64', kind))
            for hit in (True, False):
                label = name + ('-hit' if hit else '-miss')
                client = claim if hit else ''.join(line for line in claim.splitlines(True) if 'prior' not in line)
                output = '71 1 41' if hit else '1 41'
                yield label, client, output, 1
                start = client.index('            const ref pad')
                yield label+'-plain', client[:start]+client[client.index('            41:'):], output, 0


if __name__ == '__main__':
    # A linked object can expose a discarded load removed by bitcode optimization.
    sys.path.insert(0, str(HERE.parent/'sum-arguments'))
    from check import verify

    cases = list(trials())
    observed = {name: moves for name, _, _, moves in cases}
    for tool in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        clients = ((name, {}, source, expected) for name, source, expected, _ in cases)
        verify(Path(tool).resolve(), clients, observed=observed)
