"""Ordinary loop targets, the zero-visit alternative and intervening cleanup."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
HEAD = 'default UInt64\nusing symbol "std:io" @print\n'
INVOKE = 'proc invoke(here body() -> void) -> void { body() }\n'
END = 'behave @print(91:UInt64)'
FINALLY = ' finally { behave @print(78:UInt64) }'
EMPTY = ' else { behave @print(82:UInt64); return }'
COUNT = 'behave @print(i); '


def demo(body, definitions=''):
    return HEAD + definitions + 'proc demo() -> void {\n    ' + body + ';\n    ' + END + '\n}\ndemo();\n'


def loop(source, body, empty=''):
    return 'for (i in ' + source + ') { ' + body + ' }' + empty


def protected(body):
    return 'try { ' + body + ' }' + FINALLY


def samples(seed):
    for op, trace, cleanup, drained in [
            ('break', '0 91', '0 77 91', '91 95'),
            ('continue', '0 1 91', '0 77 1 77 91', '91 95 95')]:
        for name, domain in [('Compact', '0 .. 2'), ('Grouped', '(0 .. 2)')]:
            key = name + op.title()
            value = COUNT + op
            collision = 'val ' + op + ' <- 77:UInt64; '
            yield key+'Collision', demo(collision + loop(domain, value + '; behave @print(81:UInt64)')), trace
            typed = domain.replace('0 .. 2', '0:UInt64 .. 2:UInt64')
            yield key+'Typed', demo(loop(typed, value)), trace
            yield key+'Case', demo('case true of { _ -> { '+loop(domain, value)+' } }'), trace
            yield key+'Else', demo(loop(domain, value, EMPTY)), trace
            yield key+'Zero', demo(loop(domain.replace('2', '0'), value, EMPTY)), '82'
            yield key+'Defer', demo(loop(domain, 'defer { behave @print(95:UInt64) }; '+op)), drained
            inside = COUNT+'try { '+op+' } finally { behave @print(77:UInt64) }'
            yield key+'Cleanup', demo(loop(domain, inside, EMPTY)), cleanup
            yield key+'Replaced', demo(loop(domain, inside[:-2]+'; return }', EMPTY)), '0 77'
            yield key+'Dead', demo(loop(domain, COUNT+'return; { '+op+' }', EMPTY)), '0'
            body = loop(domain, value)
            yield key+'Here', demo(protected('invoke() { '+body+' }'), INVOKE), trace.removesuffix('91')+'78 91'
            yield key+'Inner', demo(protected('invoke() {{ '+loop(domain, inside)+' }}'), INVOKE), cleanup.removesuffix('91')+'78 91'
            delayed = 'defer { '+loop(domain, op)+'; behave @print(61:UInt64) }'
            yield key+'Late', demo(protected(delayed)), '78 91 61'
            nested = '{{ try { '+delayed+' } finally { behave @print(76:UInt64) } }}'
            yield key+'Outer', demo(protected(nested)), '76 61 78 91'
        for name, domain in [('Inclusive','0 ..= 1'), ('Step','0 .. 2 by 1'), ('Array','[0:UInt64, 1:UInt64]')]:
            yield name+op.title(), demo(loop(domain, COUNT+op, EMPTY)), trace
        bounds = 'proc bound(n:UInt64) -> UInt64 { behave @print(71:UInt64 + n); return n }\n'
        yield op.title()+'Bounds', demo(loop('bound(0) .. bound(2)', COUNT+op), bounds), '71 73 '+trace
        yield op.title()+'While', demo('val n <- 0:UInt64; '+protected(
            'invoke() { while (n < 2) { behave @print(n); n <- n + 1; '+op+' } }'), INVOKE), trace.removesuffix('91')+'78 91'
    for name, domain in [('Compact','0 .. 2'), ('Grouped','(0 .. 2)')]:
        yield name+'Both', demo(loop(domain, COUNT+'if (i == 0) { continue } else { break }', EMPTY)), '0 1 91'
    yield 'NestedLoop', demo('while (true) { '+loop('0:UInt64 .. 3:UInt64', COUNT+'break')+'; break }'), '0 91'
    yield 'Scan', demo(protected('invoke() { case true of { _ -> { fallthrough }; _ -> { behave @print(17:UInt64) } } }'), INVOKE), '17 78 91'
    yield 'CaseExit', demo(protected('invoke() { case true of { _ -> { break }; _ -> { behave @print(17:UInt64) } } }'), INVOKE), '78 91'
    call = HEAD + """proc invoke(here body() -> UInt64) -> UInt64 { return body() + 1:UInt64 }
proc demo() -> UInt64 {
    try { behave @print(invoke() { EXPR }) } finally { behave @print(78:UInt64) };
    return 91:UInt64
}
behave @print(demo());
"""
    for name, expr, expected in [('Normal','41:UInt64','42 78 91'), ('Feedback','continue 41:UInt64','42 78 91'),
                                  ('CallBreak','break 41:UInt64','41 78 91'), ('Outward','return 41:UInt64','78 41')]:
        yield name, call.replace('EXPR',expr), expected
    if not seed:
        payload = 'case true of { _ -> { break 41:UInt64 }; _ -> { 51:UInt64 } }'
        yield 'Payload', call.replace('EXPR', payload), '42 78 91'
        named = call.replace('behave @print(invoke() { EXPR })', 'val n <- invoke() { EXPR }; behave @print(n)')
        yield 'NamedPayload', named.replace('EXPR', payload), '42 78 91'
    fail = 'using "std:exceptions" IndexOutOfBoundsError\n'
    handler = 'try { invoke() { throw IndexOutOfBoundsError(1:UInt64, 0:UInt64) } } catch (err:const IndexOutOfBoundsError) { behave @print(72:UInt64) }'
    yield 'Caught', demo(handler+FINALLY,fail+INVOKE), '72 78 91'

    generator = (HERE.parent/'generator/__main__.cod').read_text()
    feedback = generator[generator.index('proc feedback()'):generator.index('func check_imported()')]
    yield 'Generator', HEAD+feedback+'observe();', '301 302 41'
    nested = feedback.replace('continue next', 'for (i in 0 .. 2) { break }; continue next')
    assert nested != feedback
    yield 'GeneratorInner', HEAD+nested+'observe();', '301 302 41'

    cursor = (HERE.parents[1]/'array-size-iteration/Custom.cod').read_text()
    for name, action, trace in [
            ('Break', 'break', '10 20 30 0 91'),
            ('Continue', 'continue', '10 20 30 0 40 20 30 1 40 20 91'),
            ('Return', 'return', '10 20 30 0'),
            ('Replaced', 'try { break } finally { return }', '10 20 30 0'),
            ('Dead', 'return; { continue }', '10 20 30 0')]:
        body = cursor.replace('@print(item) }', '@print(item); '+action+' }'+EMPTY+'; '+END)
        yield 'Cursor'+name, body, trace
    empty = cursor.replace('@print(item) }', '@print(item); return }'+EMPTY+'; '+END)
    yield 'CursorEmpty', empty.replace('count <- 2', 'count <- 0'), '10 20 82'


def rejected():
    for name, domain in [('Compact', '0 .. 2'), ('Grouped', '(0 .. 2)')]:
        for op in ('break', 'continue'):
            yield name+op.title()+'Value', loop(domain, op+' 41:UInt64'), 'a loop requires bare'
            yield name+op.title()+'Empty', loop(domain, '{}', ' else { '+op+' }'), 'name binding failed'
        yield name+'CrossCase', loop(domain, 'case true of { _ -> { continue } }'), 'continue cannot cross'
        yield name+'CrossDefer', loop(domain, 'defer { continue }'), 'no enclosing loop'
        yield name+'CrossScope', loop(domain, '{{ continue }}'), 'no enclosing loop'


def verify(driver):
    seed = driver.name == 'cod-seed'
    with TemporaryDirectory() as folder:
        home = Path(folder)
        (home/'.cod/packages').mkdir(parents=True)
        source = home/'__main__.cod'
        for name, text, expected in samples(seed):
            source.write_text(text)
            out = home/name
            out.mkdir()
            bc, obj = out/'app.bc', out/'app.o'
            commands = [['--translate',source,'--emit-bc',bc]] if seed else [
                ['--check-declarations',source], ['--emit-c-provider',source,out],
                ['--emit-bc',source,bc], [source,obj], ['--run',source]]
            for args in commands:
                result = run([driver,*args],cwd=home,capture_output=True,text=True,timeout=15)
                assert not result.returncode and not result.stderr, (name,result)
                assert result.stdout.split() == (expected.split() if args[0]=='--run' else []), (name,result)
            for artifact in ([bc] if seed else [bc,obj]):
                run([ROOT/'.deps/llvm/bin/clang','-O1',artifact,ROOT/'build/lib/libcod-runtime.a','-o','app'],cwd=home,check=True)
                result = run([home/'app'],cwd=home,capture_output=True,text=True,timeout=5)
                assert result.returncode == 0 and result.stdout.split() == expected.split() and not result.stderr, (name,result)
            print(name,expected)
        if seed:
            return
        for name, body, message in rejected():
            source.write_text(demo(body))
            out = home/name
            out.mkdir()
            for args in [['--check-declarations',source], ['--emit-c-provider',source,out],
                         ['--emit-bc',source,out/'app.bc'], [source,out/'app.o'], ['--run',source]]:
                result = run([driver,*args],cwd=home,capture_output=True,text=True,timeout=15)
                assert result.returncode == 1 and not result.stdout, (name,result)
                assert '__main__.cod:4:' in result.stderr and message in result.stderr, (name,result)
                assert not list(out.iterdir()), (name,result)
            print(name, 'refused')


if __name__ == '__main__':
    if not sys.argv[1:]:
        sys.exit('usage: control.py path/to/cod-seed-or-booter [...]')
    for path in sys.argv[1:]:
        verify(Path(path).resolve())
