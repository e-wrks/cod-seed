"""Compare observable custody at non-tail here entry and on both sides of it."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]


def cases():
    owned = (HERE/'CommitNotice.cod').read_text()
    yield 'Owned', owned, '17 42 release 2 17 release 1', 0
    borrowed = owned.replace('own region batch:Batch,', 'first:const Notice in G, second:const Notice in G,').replace(
        'keep_second:bool) -> void {', 'keep_second:bool) -> void ∀[const owner G] {', 1).replace(
        'send(batch.', 'send(').replace('deliver(batch,', 'deliver(batch.first, batch.second,')
    yield 'Borrowed', borrowed, '17 42 2 release 17 1 release', 0

    small = """using symbol "std:io" @print
region Batch {}
proc deliver(here send() -> void, own region batch:Batch) -> void {
    send()
}
proc replay() -> void {
    own region batch:Batch <- make region {}
    deliver(batch) {{ behave @print(17:UInt64) }}
    behave @print(1:UInt64)
}
replay();
"""
    yield 'Unused', small.replace('    send()', '    return'), 'release 1', 0
    fault = """array Row[UInt64]:UInt64
proc fault() -> UInt64 { ref row = make Row(1:UInt64, 7:UInt64); return row[1:UInt64] }
"""
    small = small.replace('region Batch {}', fault + 'region Batch {}')
    yield 'Preparation', small.replace('batch:Batch)', 'batch:Batch, v:UInt64)').replace(
        'deliver(batch)', 'deliver(batch, fault())'), 'release', 70
    yield 'Supplier', small.replace('17:UInt64', 'fault()'), 'release', 70
    yield 'AfterSend', small.replace('    send()', '    send(); behave @print(fault())'), '17 release', 70


def verify(driver):
    tool = Path(driver).resolve()
    clang = ROOT/'.deps/llvm/bin/clang'
    with TemporaryDirectory() as tmp:
        home = Path(tmp)
        (home/'.cod/packages').mkdir(parents=True)
        source = home/'__main__.cod'
        for name, program, trace, status in cases():
            source.write_text(program)
            run([tool, '--check-declarations', source], cwd=home, check=True)
            run([tool, '--emit-bc', source, 'entry.bc'], cwd=home, check=True)
            run([clang, '-O1', 'entry.bc', ROOT/'build/lib/libcod-runtime.a',
                 HERE.parent/'tail-transfer/release.c', '-Wl,--wrap=cod_lang_region_release',
                 '-o', 'entry'], cwd=home, check=True)
            for command, expected in [([home/'entry'], trace.split()),
                                      ([tool, '--run', source], trace.replace('release', '').split())]:
                r = run(command, cwd=home, capture_output=True, text=True, timeout=20)
                assert r.returncode == status and r.stdout.split() == expected, (name, r)
                if status:
                    assert 'uncaught IndexOutOfBoundsError' in r.stderr, (name, r)
                else:
                    assert not r.stderr, (name, r)
            print(name, trace, status)

        owned = (HERE/'CommitNotice.cod').read_text()
        source.write_text(owned.replace('    behave @print(count)', '    behave @print(batch.first.recipient)'))
        for args in [['--check-declarations', source], ['--emit-bc', source, 'bad.bc'],
                     ['--emit-c-provider', source, home], ['--run', source]]:
            result = run([tool, *args], cwd=home, capture_output=True, text=True, timeout=20)
            assert result.returncode and 'region custody is unproved' in result.stderr and not result.stdout, result
            assert not (home/'bad.bc').exists() and not list(home.glob('cod_providers.*'))
        print('Consumed use rejected')


if __name__ == '__main__':
    for stage in sys.argv[1:] or ['build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        verify(stage)
