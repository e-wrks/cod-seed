"""Link callback and loop drains directly, then observe failed registration separately."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import os
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CLANG = ROOT / '.deps/llvm/bin/clang'
RUNTIME = ROOT / 'build/lib/libcod-runtime.a'
ONCE = (HERE / 'Once.cod').read_text()
BLOCK = 'defer { behave @print(95:UInt64) }'
CALL = 'defer report(95:UInt64)'
REPORT = 'proc report(n:UInt64) -> void { behave @print(n) }\n'
LOOP = 'for (i in 0 .. 2) { '+BLOCK+' }'
PAIR = BLOCK+'; '+BLOCK.replace('95', '96')
RELAY = 'proc relay(here next() -> void) -> void { once(next) }\n'


def demo(body, extra=''):
    return ONCE.replace('proc demo', extra+'proc demo').replace('once() { '+BLOCK+' }', body)


def links():
    yield 'Once', ONCE, '73 95'
    yield 'Relay', demo('relay() { '+BLOCK+' }', RELAY), '73 95'
    yield 'Inline', demo('once(() => { '+BLOCK+' })'), '73 95'
    yield 'Twice', ONCE.replace('{ body() }', '{ body(); body() }'), '73 95 95'
    yield 'TwoSites', demo('once() { '+PAIR+' }'), '73 96 95'
    yield 'RangePair', demo(LOOP), '73 95 95'
    yield 'NestedLoop', demo('for (i in 0 .. 2) { '+LOOP+' }'), '73 95 95 95 95'
    yield 'TwoCalls', demo('once() { '+BLOCK+' }; once() { '+BLOCK.replace('95','96')+' }'), '73 96 95'
    yield 'Range', demo(LOOP.replace('.. 2', '.. 1')), '73 95'
    yield 'Zero', demo('val n <- 0:UInt64; for (i in 0 .. n) { '+BLOCK+' }'), '73'
    yield 'Never', ONCE.replace('{ body() }', '{}'), '73'
    yield 'While', demo('val n <- 0:UInt64; while (n < 2) { n <-:+ 1; '+BLOCK+' }'), '73 95 95'
    for op, expected in [('break', '73 95'), ('continue', '73 95 95'), ('return', '95')]:
        yield op.title(), demo('for (i in (0 .. 2)) { '+BLOCK+'; '+op+' }'), expected
    yield 'FreeOnly', demo(BLOCK.replace('95','71')+'; behave @print(73:UInt64); return; '+LOOP), '73 71'
    yield 'Mixed', demo(BLOCK.replace('95','71')+'; '+LOOP.replace(BLOCK, PAIR)+'; '+BLOCK.replace('95','72')), '73 72 96 95 96 95 71'
    yield 'Outer', demo('{{ once() { '+BLOCK+' }; behave @print(72:UInt64) }};'), '72 95 73'
    yield 'Separate', demo(LOOP.replace(BLOCK, '{{ '+BLOCK+' }}; '+BLOCK.replace('95','96'))), '95 95 73 96 96'
    yield 'Full', demo('once() {{ '+BLOCK+' }}'), '95 73'
    yield 'Prepared', demo('once() { '+CALL+' }', REPORT), '73 95'
    yield 'Delayed', demo('once() { defer { report(95:UInt64) } }', REPORT), '73 95'
    timing = 'val n <- 41:UInt64; for (i in 0 .. 2) { defer report(n); defer { behave @print(n) }; n <-:+ 1 }'
    yield 'Timing', demo(timing, REPORT), '73 43 42 43 41'
    acquire = 'try { for (i in 0 .. 1) { '+PAIR+' } } catch (err:const OutOfMemoryError) { behave @print(81:UInt64) };'
    errors = 'using "std:exceptions" OutOfMemoryError\n'
    yield 'Acquire', errors+demo(acquire), '73 96 95'
    yield 'FullAcquire', errors+demo('once() {{ '+acquire+' }}'), '96 95 73'
    yield 'InnerAcquire', errors+demo('once() { {{ '+acquire+' }} }'), '96 95 73'


def destinations():
    for kind, action in [('Call', CALL), ('Block', BLOCK), ('Loop', LOOP)]:
        for form in ['Full', 'Inner']:
            body = '{{ '+action+' }}'
            if form == 'Inner':
                body = '{ '+body+' }'
            yield form+kind, demo('once() '+body, REPORT if kind=='Call' else ''), '95 95 73' if kind=='Loop' else '95 73'
    yield 'SupplierLoop', demo('once() { '+LOOP+' }'), '73 95 95'
    delayed = 'defer { behave @print(n) }'
    both = 'val n <- 41:UInt64; once() { {{ '+delayed+' }}; '+delayed+' }; n <- 43:UInt64'
    yield 'Both', demo(both), '41 73 43'
    for kind, action in [('Eager', 'defer report(n)'), ('Late', delayed)]:
        changes = 'val n <- 41:UInt64; '+action+'; (n <- 43:UInt64):void'
        for form, block in [('Full','{{ '+changes+' }}'), ('Inner','{ {{ '+changes+' }} }')]:
            program = demo('once() '+block, REPORT)
            yield form+kind, program, '41 73' if kind == 'Eager' else '43 73'
    yield 'FullVisits', demo('once() {{ for (i in 0 .. 2) { defer report(i) } }}', REPORT), '1 0 73'
    yield 'InnerVisits', demo('once() { {{ for (i in 0 .. 2) { defer report(i) } }} }', REPORT), '1 0 73'
    yield 'MixedVisits', demo('once() {{ '+BLOCK.replace('95','71')+'; '+LOOP.replace(BLOCK, PAIR)+' }}'), '96 95 96 95 71 73'
    yield 'RepeatedScope', demo('for (i in 0 .. 2) { once() { {{ '+BLOCK+' }} } }'), '95 95 73'
    yield 'ReturnFull', demo('once() {{ '+BLOCK+'; return }}'), '95 73'


def invalid():
    yield 'AlreadyDraining', demo('once() {{ defer { if (false) { '+BLOCK+' } } }}')
    yield 'ExpiredIndex', demo('once() {{ for (i in 0 .. 2) { defer { behave @print(i) } } }}')
    receiver = 'proc offer(here body(i:UInt64) -> void) -> void { body(1:UInt64) }\n'
    yield 'ExpiredReceiver', demo('offer() (i) => { defer { behave @print(i) } }', receiver)


def execute(home, trace, fail=0, records=''):
    result = run([home/'app'], cwd=home, capture_output=True, text=True, timeout=15,
                 env=dict(os.environ, FAIL_DEFER=str(fail)))
    assert result.returncode == 0 and result.stdout.split() == trace.split(), result
    assert result.stderr.split() == records.split(), result


def verify(driver, tests):
    seed = driver.name == 'cod-seed'
    with TemporaryDirectory() as folder:
        home = Path(folder)
        (home/'.cod/packages').mkdir(parents=True)
        source = home/'__main__.cod'
        run([CLANG, '-I', ROOT/'booter/shared', '-c', HERE/'observe_defer.c', '-o', 'observe.o'], cwd=home, check=True)
        for name, text, trace in tests:
            source.write_text(text)
            out = home/name
            out.mkdir()
            bc = out/'app.bc'
            obj = out/'app.o'
            if seed:
                run([driver, '--translate', source, '--emit-bc', bc], cwd=home, check=True)
            else:
                for args in [['--check-declarations', source], ['--emit-c-provider', source, out],
                             ['--emit-bc', source, bc], [source, obj], ['--run', source]]:
                    result = run([driver, *args], cwd=home, capture_output=True, text=True, timeout=20)
                    assert result.returncode == 0 and not result.stderr, (name, result)
                    assert result.stdout.split() == (trace.split() if args[0]=='--run' else []), (name, result)
            for artifact in ([bc] if seed else [bc, obj]):
                run([CLANG, '-O1', artifact, RUNTIME, '-o', 'app'], cwd=home, check=True)
                execute(home, trace)
            print(name, trace)
            if name.endswith('Acquire') or name in ('FreeOnly', 'Mixed'):
                run([CLANG, '-O1', bc, 'observe.o', RUNTIME, '-Wl,--wrap=cod_lang_defer_allocate',
                     '-Wl,--wrap=cod_lang_defer_free', '-o', 'app'], cwd=home, check=True)
                if name == 'FreeOnly':
                    execute(home, trace)
                    continue
                if name == 'Mixed':
                    execute(home, trace, 0, 'allocate '*4+'free '*4)
                    continue
                execute(home, trace, 0, 'allocate allocate free free')
                execute(home, '81 73', 1, 'fail')
                prior = '81 73 95' if name == 'Acquire' else '81 95 73'
                execute(home, prior, 2, 'allocate fail free')
                print('Refused first 81 73, second', prior)

        for name, text in invalid():
            source.write_text(text)
            out = home/name
            out.mkdir()
            modes = [['--translate', source, '--emit-bc', out/'app.bc']] if seed else [
                ['--check-declarations', source], ['--emit-c-provider', source, out],
                ['--emit-bc', source, out/'app.bc'], [source, out/'app.o'], ['--run', source]]
            line = text.count('\n', 0, text.rindex('defer ')) + 1
            for args in modes:
                result = run([driver, *args], cwd=home, capture_output=True, text=True, timeout=20)
                assert result.returncode == (2 if seed else 1), (name, result)
                assert not result.stdout and not any(out.iterdir()), (name, result)
                assert f'__main__.cod:{line}:' in result.stderr, (name, result)
            print(name, 'refused', line)


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed','build/bin/cod-booter','build/checked/bin/cod-booter']:
        verify(Path(path).resolve(), [*links(), *destinations()])
