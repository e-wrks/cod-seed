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
