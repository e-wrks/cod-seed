"""Check each product operation before observing its live destination."""
from pathlib import Path
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
build = Path(sys.argv[1]).resolve()
compiler = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else build / 'bin/cod-booter'


def check(source, expected=None, *, trusted=False, error=None):
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        client = work / '__main__.cod'
        client.write_text(source)
        providers = work / 'providers'
        providers.mkdir()
        for mode in ('--check-declarations', '--emit-c-provider', '--run'):
            target = [providers] if mode == '--emit-c-provider' else []
            result = subprocess.run([compiler, mode, client, *target], capture_output=True, text=True)
            if error:
                assert 0 < result.returncode < 126 and error in result.stderr, result
                assert not result.stdout and not list(providers.iterdir()), result
            else:
                assert not result.returncode and not result.stderr, result
                assert result.stdout.split() == (expected.split() if mode == '--run' else []), result
                if mode == '--emit-c-provider':
                    for ext in ('h', 'c'):
                        assert (providers / f'cod_providers.{ext}').stat().st_size
        if trusted:
            ir = work / 'main.ll'
            subprocess.run([build / 'bin/cod-seed', '--translate', client, '--emit-llvm', ir], check=True)
            exe = work / 'linked'
            subprocess.run([build / 'bin/clang', '-O1', ir, build / 'lib/libcod-runtime.a', '-o', exe], check=True)
            assert subprocess.check_output([exe], text=True).split() == expected.split()


bits = (here / 'Payload.cod').read_text()
check(bits, '41 43 41 43', trusted=True)
check(bits.replace('    dst <- src', '    assert (dst <- src).full.first == 41:UInt64'),
      '41 43 41 43', trusted=True)
check(bits.replace('dst:Node', 'dst:const Node'), error=':8:5: error:')
check(bits.replace('    dst <- src', '    dst <- src.full'), error='does not match the required type')
check(bits.replace('print(dst.full.first)', 'print(dst.full.first);').replace(
    '    dst <- src', '    (dst <- src).tag <- 97:UInt8'), error='writable place')
print('Nested payload, live destination, readonly use and incompatible input checked')
check(bits.replace('    dst <- src', '''    const ref saved = (dst <- src)
    dst.full.first <- 52:UInt64
    assert saved.full.first == 52:UInt64'''), '41 43 41 43', trusted=True)

through = (here / 'Through.cod').read_text()
for source in (through, through.replace('ref left:', 'const ref left:')):
    check(source, '20 20 20 20 ' * 2)
check(through.replace('ref left:Tag', 'ref left:const Tag'), error='writable place')

# A pointer is checked even if the fixture happens to supply a target.
pointer = through.replace('ref left:', 'ptr left:').replace('ref right:', 'ptr right:')
pointer = pointer[:pointer.index('    assert dst.left')] + pointer[pointer.index('    behave @print(a.code)'):]
check(pointer, error='must be caught or declared')
caught = 'using "std:exceptions" NullPointerException\n' + pointer.replace(
    '    dst <- src', '    try { (dst <- src):void } catch (e:const NullPointerException) { behave @print(71) };')
check(caught, '20 20 ' * 2)
check(caught.replace('left = a', 'left = null').replace('left = b', 'left = null'), '71 10 20 ' * 2)
check(caught.replace('right = a', 'right = null'), '71 20 20 ' * 2)
print('Crossed aliases, fixed slots, readonly rejection and checked nulls matched')

policy = (here / 'Policy.cod').read_text()
check(policy, '41 43')
marked = 'transfer Range { last, first }'
for spelling in ('transfer Missing { first }', 'transfer Range { absent }',
                 'transfer Range { first, first }', marked + '\n' + marked,
                 'transfer Range { size }', 'transfer Range { }', 'transfer Range { first.code }'):
    check(policy.replace(marked, spelling), error=': error:')
print('Contextual transfer, local field selection and rejected policies checked')
