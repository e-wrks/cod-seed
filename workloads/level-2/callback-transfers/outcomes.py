"""Compare prepared invocation outcomes with the corresponding delayed body."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CLANG = ROOT / '.deps/llvm/bin/clang'
RUNTIME = ROOT / 'build/lib/libcod-runtime.a'
BASE = (HERE / 'Deferred.cod').read_text()
ACTIVE = (HERE / 'Active.cod').read_text()
OBSERVER = 'defer { if returning (val x:UInt64) { behave @print(x) } }; '
FINAL = 'proc final() -> UInt64 { behave @print(96:UInt64); return 93:UInt64 }\n'
ERRORS = 'using "std:exceptions" { IndexOutOfBoundsError, UnhandledDeferError }\n'
THROW = 'throw IndexOutOfBoundsError(1:UInt64, 0:UInt64)'
CATCH = 'defer catch (err:const IndexOutOfBoundsError) { behave @print(81:UInt64) }; '
INSPECT = """proc inspect() -> void {
    try { behave @print(demo()) }
    catch (err:const IndexOutOfBoundsError) { behave @print(87:UInt64) }
    catch (pending:const UnhandledDeferError) { behave @print(88:UInt64) }
}
inspect();"""
INVOKE = """proc invoke(here body() -> void) -> UInt64 {
    effect @reject = () => { behave @print(74:UInt64); return 41:UInt64 }
    defer { if returning (val x:UInt64) { behave @print(85:UInt64); behave @print(x) } }
    defer body();
    behave @print(80:UInt64)
    return 99:UInt64
}
"""
VISIT = """proc visit(i:UInt64) -> void {
    if (i == 1:UInt64) { read() } else { behave @print(i) }
}
"""


def before_demo(text):
    return BASE.replace('proc demo', text + 'proc demo')


def paired(name, source, trace, call='read()'):
    written = 'defer '+call+';'
    assert written in source
    yield name, source, trace
    yield name+'Block', source.replace(written, 'defer { '+call+':void };'), trace


def samples():
    yield from paired('Read', BASE, '70 71 17')
    yield from paired('Discard', BASE.replace('read() -> void', 'read() -> UInt64'), '70 71 17')
    record = 'proc record(x:UInt64) -> void { behave @print(x) }\n'
    eager = before_demo(record).replace('read() -> void', 'read() -> UInt64').replace(
        'defer read();', 'defer record(read()); behave @print(90:UInt64);')
    yield 'Prepare', eager, '70 71 17'
    yield 'Enter', eager.replace('defer record(read());', 'defer { record(read()) };'), '90 70 71 17'
    formal = before_demo(
        'proc invoke(here body() -> void) -> void { defer { behave @print(82:UInt64) }; '
        'defer body(); behave @print(80:UInt64) }\n').replace(
        'defer read();', 'defer { behave @print(83:UInt64) }; '
        'invoke() { behave @print(71:UInt64); return 17:UInt64 }; behave @print(90:UInt64);')
    yield from paired('Formal', formal, '80 71 82 83 17', 'body()')
    relay = before_demo('proc relay() -> void { read() }\n')
    yield from paired('Relay', relay.replace('defer read()', 'defer relay()'), '70 71 17', 'relay()')
    changed = OBSERVER+'defer read(); effect @reject = () => { behave @print(74:UInt64); return 41:UInt64 }'
    yield from paired('Reinstall', BASE.replace('defer read()', changed), '70 74 41 41')
    middle = before_demo('proc middle() -> void { defer { behave @print(82:UInt64) }; defer read(); }\n')
    middle = middle.replace('    defer read();', '    defer { behave @print(83:UInt64) }; middle(); behave @print(90:UInt64)')
    yield from paired('Middle', middle, '70 71 82 83 17')
    tail = before_demo(FINAL)
    yield from paired('Cancelled', tail.replace('return 91:UInt64', 'effect return final()'), '70 71 17')
    yield from paired('Incoming', tail.replace('return 17:UInt64', 'effect return final()'), '70 71 96 93')
    observed = before_demo(FINAL+INVOKE).replace('    defer read();\n    return 91:UInt64',
        '    val x <- invoke() { read() }; behave @print(86:UInt64); behave @print(x); return 99:UInt64')
    yield from paired('Observer', observed, '80 70 74 85 41 86 41 99', 'body()')
    replace = observed.replace(INVOKE.splitlines()[2], '    defer { return 53:UInt64 }')
    yield from paired('Replace', replace, '80 70 74 86 53 99', 'body()')
    arrival = observed.replace('return 41:UInt64', 'effect return final()')
    yield from paired('Arrival', arrival, '80 70 74 96 86 93 99', 'body()')
    repeated = before_demo(VISIT).replace('defer read();', OBSERVER+'for (i in 0 .. 2) { defer visit(i); }')
    yield 'Repeated', repeated, '70 71 0 17 17'
    yield 'Immediate', ACTIVE, '41 42 99'
    attempt, test = ACTIVE.split('proc test()')
    for name in ['Stored', 'Nominal', 'Both']:
        action = 'defer go(); return 91:UInt64'
        left = attempt if name == 'Nominal' else attempt.replace('return go()', action)
        right = test if name == 'Stored' else test.replace('return go()', action)
        yield from paired(name, left+'proc test()'+right, '41 42 99', 'go()')
    # A projection before or after a real call must not receive a stale target.
    projected = 'using "monad" pure\n'+ACTIVE.replace('return go()', 'defer go(); return 91:UInt64')
    marker = '    defer go(); return 91:UInt64\n}\nbehave'
    assert projected.count(marker) == 1
    for name, calls in [('ProjectLast', 'defer bill(); defer go();'), ('ProjectFirst', 'defer go(); defer bill();')]:
        actions = '    action bill = make pure[val UInt64](11:UInt64) in g;\n    '+calls
        yield name, projected.replace(marker, actions+' return 91:UInt64\n}\nbehave'), '41 42 99'
    errors = ERRORS+BASE.replace('behave @print(demo());', INSPECT)
    yield from paired('Pending', errors.replace('return 91:UInt64', THROW), '70 71 17')
    earlier = errors.replace('proc demo', 'proc fail() -> void { '+THROW+' }\nproc demo')
    earlier = earlier.replace('defer read();', CATCH+'defer read(); defer fail();')
    yield from paired('Earlier', earlier, '70 71 81 17')
    yield from paired('Residual', earlier.replace(CATCH, ''), '70 71 88')
    for label, prefix in [('Unhandled', ''), ('Handled', CATCH)]:
        test = errors.replace('defer read();', prefix+'defer read();')
        yield from paired('Target'+label, test.replace('return 17:UInt64', THROW), '70 71 87')
        ordinary = test.replace('behave @reject()', THROW)
        yield from paired('Ordinary'+label, ordinary, '70 81 91' if prefix else '70 88')


def verify(driver):
    with TemporaryDirectory() as folder:
        home = Path(folder)
        (home/'.cod/packages').mkdir(parents=True)
        source = home/'__main__.cod'
        observer = HERE.parent/'installation-scopes/observe_defer.c'
        run([CLANG, '-I', ROOT/'booter/shared', '-c', observer, '-o', 'observe.o'], cwd=home, check=True)
        for name, text, trace in samples():
            source.write_text(text)
            out = home/name
            out.mkdir()
            bc, obj = out/'app.bc', out/'app.o'
            for args in [['--check-declarations', source], ['--emit-c-provider', source, out],
                         ['--emit-bc', source, bc], [source, obj], ['--run', source]]:
                result = run([driver, *args], cwd=home, capture_output=True, text=True, timeout=20)
                assert result.returncode == 0 and not result.stderr, (name, result)
                assert result.stdout.split() == (trace.split() if args[0]=='--run' else []), (name, result)
            for artifact in [bc, obj]:
                run([CLANG, '-O1', artifact, RUNTIME, '-o', 'app'], cwd=home, check=True)
                result = run([home/'app'], cwd=home, capture_output=True, text=True, timeout=10, check=True)
                assert not result.stderr and result.stdout.split() == trace.split(), (name, result)
            if name == 'Repeated':
                run([CLANG, '-O1', bc, 'observe.o', RUNTIME, '-Wl,--wrap=cod_lang_defer_allocate',
                     '-Wl,--wrap=cod_lang_defer_free', '-o', 'app'], cwd=home, check=True)
                result = run([home/'app'], cwd=home, capture_output=True, text=True, timeout=10, check=True)
                assert result.stdout.split() == trace.split(), result
                assert result.stderr.split() == ['allocate', 'allocate', 'free', 'free'], result
            print(name, trace)


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        verify(Path(path).resolve())
