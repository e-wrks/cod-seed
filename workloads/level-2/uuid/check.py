#!/usr/bin/env python3
"""CoD v0.7.0 UUID values. Use one regular checked booter per invocation."""
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
DRIVER = Path(sys.argv[1]).resolve()
BUILD = DRIVER.parents[1]
if BUILD.name == 'checked':
    BUILD = BUILD.parent


def invoke(*args, expected=''):
    result = subprocess.run(args, capture_output=True, text=True, timeout=90)
    assert result.returncode == 0 and not result.stderr, (args, result)
    assert result.stdout == expected, (args, result.stdout, expected)


def modes(home, source, expected):
    providers = home / source.stem
    providers.mkdir()
    invoke(DRIVER, '--check-declarations', source)
    invoke(DRIVER, '--emit-c-provider', source, providers)
    assert sorted(f.name for f in providers.iterdir()) == ['cod_providers.c', 'cod_providers.h']
    if expected is not None:
        invoke(DRIVER, '--run', source, expected=expected)
    print(source.stem, 'passed')
    return providers


def reject(home, text, diagnostic):
    source = home / 'Reject.cod'
    source.write_text(text)
    with tempfile.TemporaryDirectory(dir=home) as output:
        for mode in ('--check-declarations', '--emit-c-provider', '--run'):
            args = [DRIVER, mode, source]
            if mode == '--emit-c-provider':
                args.append(output)
            result = subprocess.run(args, capture_output=True, text=True, timeout=90)
            assert result.returncode in (1, 2, 8) and not result.stdout, result
            assert diagnostic in result.stderr and not list(Path(output).iterdir()), result


def spell(number):
    text = f'{number:032x}'
    return '-'.join(text[i:j] for i, j in ((0, 8), (8, 12), (12, 16), (16, 20), (20, 32)))


def round_trip(home):
    input_file = home / 'Values.cod'
    body = [(HERE / 'Format.cod').read_text(), 'proc values() -> void {', '    compare()']
    expected = []
    for number in [0, 2**128 - 1, 0x00112233445566778899aabbccddeeff, 2**127, 2**64, 1]:
        canonical = spell(number)
        high, low = divmod(number, 2**64)
        value = 0
        for octet in number.to_bytes(16, 'little'):
            value = (value * 131 + octet) % 2**56
        for text in [canonical, canonical.upper(), canonical[:28] + canonical[28:].upper()]:
            body.append(f'    valid("{text}", "{canonical}", {high}:UInt64, {low}:UInt64)')
            expected.append(value)
    for i in range(36):
        for text in (canonical[:i], canonical[:i] + '界' + canonical[i+1:],
                     canonical[:i] + ('1' if canonical[i] == '-' else 'z') + canonical[i+1:]):
            body.append(f'    invalid("{text}")')
            expected.append(i)
    for suffix in (' ', r'\0', 'x'):
        body.append(f'    invalid("{canonical}{suffix}")')
        expected.append(36)
    input_file.write_text('\n'.join(body + ['}', 'values();', '']))
    modes(home, input_file, ''.join(f'{value}\n' for value in expected))
    print('round trips and malformed byte offsets', len(expected))


with tempfile.TemporaryDirectory() as directory:
    home = Path(directory)
    round_trip(home)
    hash_output = '44771166335330897\n'
    pair_output = '4822678189205111\n9843086184167632639\n3\n'
    ctor_output = '0\n18446744073709551615\n7\n3\n3\n7\n'
    modes(home, HERE / 'Constructor.cod', ctor_output)
    modes(home, HERE / 'Retained.cod', '7\n5\n')
    modes(home, HERE / 'Words.cod', '')
    ctor = (HERE / 'Constructor.cod').read_text()
    for bad in ('hi', 'lo', 'low'):
        reject(home, ctor.replace('-> high', '-> ' + bad), 'Reject.cod:13:')
    modes(home, HERE / 'Type.cod', hash_output)
    modes(home, HERE / 'Pair.cod', pair_output)
    reject(home, (HERE / 'Type.cod').read_text().replace('a.low == 42:UInt64', 'a == a'), 'Reject.cod:5:12:')
    reject(home, 'using "std:os-storage" raise_lookup_io as fail_io\n', 'Reject.cod:1:1:')
    modes(home, HERE / 'Request.cod', '41\n')
    providers = modes(home, HERE / 'Host.cod', None)
    obj = home / 'host.o'
    exe = home / 'run'
    invoke(DRIVER, HERE / 'Host.cod', obj)
    invoke(BUILD / 'bin/clang', '-Wl,--wrap=getentropy', obj, providers / 'cod_providers.c',
           HERE / 'host.c', BUILD / 'lib/libcod-runtime.a', '-o', exe)
    host_output = '16384\n9223372036854775808\n18446744073709506559\n13835058055282163711\n71\n'
    invoke(exe, expected=host_output)
    print('observed Nil and Max inputs and checked host failure')

    if sys.argv[2:] == ['seed']:
        for label, output in [
            ('Retained', '7\n5\n'), ('Words', ''), ('Constructor', ctor_output),
            ('Type', hash_output), ('Pair', pair_output), ('Host', host_output),
        ]:
            command = home / '__main__.cod'
            command.write_bytes((HERE / (label + '.cod')).read_bytes())
            llvm = home / 'command.ll'
            with tempfile.TemporaryDirectory(dir=home) as stage:
                invoke(BUILD / 'bin/cod-seed', '--translate', command, '--emit-llvm', llvm,
                       '--emit-c-provider', stage)
                invoke(BUILD / 'bin/clang', '-Wl,--wrap=getentropy', llvm, Path(stage) / 'cod_providers.c',
                       HERE / 'host.c', BUILD / 'lib/libcod-runtime.a', '-o', exe)
                invoke(exe, expected=output)
                print('trusted', label, 'passed')
