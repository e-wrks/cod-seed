"""Keep one checked capture when invoke is selected by different routes."""
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

from regional import HERE, ROOT, CLANG, RUNTIME

HEADER = '''default UInt64
using symbol "std:io" @print
'''
INVOKE = (HERE/'Invoke.cod').read_text().strip()
DIRECT = 'using "./Invoke.cod" invoke'
RELAY = 'using "./Relay.cod" invoke'
ARRAY = 'const ref xs = make array[UInt64, UInt64](2:UInt64, 17:UInt64);'
READ = 'behave @print(xs[0])'
WRITE = '(xs[0] <- 41:UInt64):void'
MARK = 'behave @print(73:UInt64)'
BOX = 'data Box { tag:UInt64 }'


def demo(operation, storage=ARRAY):
    return 'proc demo() -> void {\n    '+storage+'\n    '+operation+'\n}\n'


def clients(seed):
    for route, directive in [('Beside', INVOKE), ('Direct', DIRECT), ('Relay', RELAY)]:
        files = {'Invoke.cod': INVOKE, 'Relay.cod': DIRECT+'; export invoke;'}
        header = HEADER+directive+'\n'
        for label, body, expected in [
                ('Read', 'invoke() {{ '+READ+' }}', '17'),
                ('Write', 'invoke() {{ '+WRITE+' }}; '+READ, '41'),
                ('Nested', 'invoke() {{ invoke() {{ '+READ+' }} }}; '+MARK, '17 73'),
                ('Prepared', 'invoke() {{ defer '+READ+'; '+WRITE+' }}; '+MARK, '17 73'),
                ('Delayed', 'invoke() {{ defer { '+READ+' }; '+WRITE+' }}; '+MARK, '41 73')]:
            if seed and label in ('Nested', 'Prepared'):
                continue  # Outlined supplier and prepared builtin limits.
            proc = demo(body)
            yield label+route, files, header+proc+'demo();\n', expected, 0
            if route != 'Beside' and label in ('Read', 'Write'):
                # Both callbacks call exactly the same definition in one build.
                shared = HEADER+INVOKE+'\nexport '+proc.replace('demo()', 'before()')
                main = header+'using "./Invoke.cod" before;\n'+proc+'before(); demo();\n'
                yield 'Shared'+label+route, {**files, 'Invoke.cod': shared}, main, expected+' '+expected, 0
        # Capture the slot itself. Rebinding inside the callback changes
        # which array the supplier reads after the call.
        slots = 'ref xs = make Items(2:UInt64, 17:UInt64); const ref ys = make Items(2:UInt64, 41:UInt64);'
        change = 'invoke() {{ '+READ+'; (xs = ys):void }}; '+READ
        main = header+'array Items[UInt64]:UInt64\n'+demo(change, slots)+'demo();\n'
        yield 'Rebind'+route, files, main, '17 41', 0
        # An onward call visits the same supplier twice.
        forward = ('proc relay(here take() -> void) -> void { take(); take() }\n'+
                   INVOKE.replace('{ body() }', '{ relay(body) }'))
        call = 'invoke() {{ '+READ+'; '+WRITE+' }}; '+READ
        main = header.replace(INVOKE, forward)+demo(call)+'demo();\n'
        yield 'Forward'+route, {**files, 'Invoke.cod': forward}, main, '17 41 41', 0
        record = 'proc record(n:UInt64) -> void { behave @print(n) }\n'
        call = 'invoke() {{ defer record(xs[0]); '+WRITE+' }}; '+MARK
        yield 'PreparedCall'+route, files, header+record+demo(call)+'demo();\n', '17 73', 0
        for label, declaration in [('Box', BOX), ('SelectedBox', 'using "./Box.cod" Box;')]:
            env = {**files, 'Box.cod': 'export '+BOX}
            prefix = header+declaration+'\n'
            construct = 'const ref box = make Box { tag <- 17:UInt64 };'
            use = 'invoke() {{ behave @print(box.tag) }}'
            yield label+route, env, prefix+demo(use, construct)+'demo();\n', '17', 0
            see = 'proc see(box:const Box in O) -> void forall[const owner O] { '+use+' }\n'
            yield label+'Formal'+route, env, prefix+see+demo('see(box)', construct)+'demo();\n', '17', 0
        for name in ('HereSpan', 'HereRecord', 'Guard'):
            text = (HERE/(name+'.cod')).read_text().replace(DIRECT, directive)
            moves = int(name == 'HereRecord' or (name == 'HereSpan' and not seed))
            yield name+route, files, text, '17' if name == 'Guard' else '17 42', moves
        if not seed:
            frozen = 'ref xs:const Items = make Items(2:UInt64, 17:UInt64);'
            text = header+'array Items[UInt64]:UInt64\n'+demo('invoke() {{ '+WRITE+' }}', frozen)+'demo();\n'
            yield 'Readonly'+route, files, text, None, 0
            guard = (HERE/'Guard.cod').read_text().replace(DIRECT, directive)
            outside = guard.replace('        invoke() {{ show(prior) }}\n    }', '    }\n    invoke() {{ show(prior) }}')
            yield 'Outside'+route, files, outside, None, 0


def verify(driver):
    seed = driver.name == 'cod-seed'
    with TemporaryDirectory() as tmp:
        observer = ROOT/'workloads/level-3/fixity-expressions/observe_move.c'
        wrapper = Path(tmp)/'observer.o'
        run([CLANG, '-DTRACE_MOVES', '-c', observer, '-o', wrapper], check=True)
        for name, files, text, expected, moves in clients(seed):
            home = Path(tmp)/name
            (home/'.cod/packages').mkdir(parents=True)
            for filename, code in files.items():
                (home/filename).write_text(code+'\n')
            source = home/'__main__.cod'
            source.write_text(text)
            bc, obj = home/'client.bc', home/'client.o'
            provider = home/'provider'
            provider.mkdir()
            if seed:
                run([driver, '--translate', source, '--emit-bc', bc], cwd=home, check=True)
            else:
                for args in (['--check-declarations', source], ['--emit-c-provider', source, provider],
                             ['--emit-bc', source, bc], [source, obj], ['--run', source]):
                    # The standalone initialization walk still misses Outside.
                    outside = name.startswith('Outside')
                    if outside and args[0] in ('--check-declarations', '--emit-c-provider'):
                        continue
                    r = run([driver, *args], cwd=home, capture_output=True, text=True, timeout=20)
                    if expected is None:
                        reason = 'not established on every path' if outside else 'A writable place is required'
                        assert r.returncode == 1 and reason in r.stderr and '__main__.cod:' in r.stderr, (name, r)
                        assert not r.stdout and not bc.exists() and not obj.exists() and not any(provider.iterdir())
                    else:
                        assert r.returncode == 0 and not r.stderr, (name, r)
                        assert r.stdout.split() == (expected.split() if args[0] == '--run' else []), (name, r)
                if expected is None:
                    print(name, 'refused')
                    continue
            for artifact in ([bc] if seed else [bc, obj]):
                for observe in ([False, True] if name.startswith(('HereSpan', 'HereRecord')) else [False]):
                    extra = [wrapper, '-Wl,--wrap=mremap'] if observe else []
                    run([CLANG, '-O1', artifact, RUNTIME, *extra, '-o', 'app'], cwd=home, check=True)
                    r = run([home/'app'], cwd=home, capture_output=True, text=True, timeout=20)
                    assert r.returncode == 0 and r.stdout.split() == expected.split(), (name, r)
                    assert r.stderr.splitlines() == (['large move'] * moves if observe else []), (name, r)
            if name.startswith(('HereSpan', 'HereRecord')):
                print(name, expected, 'moves', moves)
            else:
                print(name, expected)


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        verify(Path(path).resolve())
