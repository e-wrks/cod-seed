"""Check declared price delivery before cleanup and at the caller."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CLANG = ROOT/'.deps/llvm/bin/clang'
RUNTIME = ROOT/'build/lib/libcod-runtime.a'
SOURCE = (HERE/'Missing.cod').read_text()
OBSERVER = '''defer { if returning (val n) {
        if (n == 16777217.0:Float64) { return 71.0:Float64 }
        if (n == 16777219.0:Float64) { return 73.0:Float64 }
        return 99.0:Float64
    } }; '''
FORMS = {
    'If': 'if (flag) { A } else { B }',
    'Case': 'case flag of { true -> { A }; false -> { B } }',
    'Try': ('try { if (flag) { throw IndexOutOfBoundsError(1:UInt64, 0:UInt64) }; B } '
            'catch (bad:const IndexOutOfBoundsError) { A }'),
    'Break': 'case flag of { true -> { break A }; false -> { B } }',
}
PRODUCERS = '''proc left() -> UInt32 { behave @print(51:UInt64); return 16777217:UInt32 }
proc right() -> Float32 { behave @print(52:UInt64); return 19.0:Float32 }
'''
LINE = 'type Line =: UInt32\ntype Column =: UInt32\n'


def price(body, result='Float64', default='Float32', extra=''):
    prefix = 'default '+default+'\n'
    if 'IndexOutOfBoundsError' in body:
        prefix += 'using "std:exceptions" IndexOutOfBoundsError\n'
    definition = extra+'func price(flag:bool) -> '+result+' { '+body+' }'
    if extra == PRODUCERS:
        definition = extra+'proc price(flag:bool) -> '+result+' { return '+body+' }'
    return prefix+SOURCE.replace('proc price(flag:bool) -> UInt8 { 42 }', definition)


def cases(seed):
    exact = '16777217 16777219'
    rounded = '16777216 16777220'
    yield 'Separate', price('if (flag) { return 16777217.0 }; 16777219.0'), exact
    for kind, form in FORMS.items():
        if seed and kind == 'Break':
            continue

        def choice(a, b):
            return form.replace(' A ', ' '+a+' ').replace(' B ', ' '+b+' ')

        plain = choice('16777217.0','16777219.0')
        yield kind+'Price', price(plain), exact
        yield kind+'Returned', price('return '+plain), exact
        yield kind+'Observed', price(OBSERVER+plain), '71 73'
        yield kind+'Grouped', price('('+plain+')'), exact
        yield kind+'InnerGroup', price(choice('{ 16777217.0 }', '{ 16777219.0 }')), exact
        yield kind+'LocalNarrow', price('val x:Float32 <- '+plain+'; x'), rounded
        yield kind+'Arithmetic', price(choice('16777217.0 + 0.0:Float32', '16777219.0 + 0.0:Float32')), rounded
        yield kind+'Local', price('val x:Float64 <- '+plain+'; x'), exact
        yield kind+'Byte', price(choice('42','43'), 'UInt8', 'UInt64'), '42 43'
        yield kind+'Narrow', price(choice('16777217.0:Float32','16777219.0:Float32')), rounded
        yield kind+'Earlier', price('val x <- 16777217.0; val y <- 16777219.0; '+choice('x','y')), rounded
        yield kind+'Scope', price(choice('{{ 16777217.0 }}','{{ 16777219.0 }}')), rounded
        yield kind+'Line', price(choice('17:Line','19:Line'), 'Line', extra=LINE), '17 19'
        for pair, a, b, trace in [('UIntFloat','16777217:UInt32','19.0:Float32','16777217 19'),
                                  ('FloatPair','17.0:Float32','16777219.0:Float64','17 16777219')]:
            yield kind+pair, price(choice(a,b)), trace
            yield kind+pair+'Reverse', price(choice(b,a)), ' '.join(reversed(trace.split()))
        yield kind+'PriorObserved', price(OBSERVER+choice('16777217.0:Float32','16777219.0:Float32')), '99 99'
        yield kind+'Nested', price('if (flag) { '+plain+' } else { '+plain+' }'), exact
        yield kind+'TypedLocal', price('val x:Float64 <- '+choice('16777217:UInt32','19.0:Float32')+'; x'), '16777217 19'
        yield kind+'Common', price('val x <- '+choice('16777217:UInt32','19.0:Float32')+'; x'), '16777217 19'
        yield kind+'ObservedValue', price(OBSERVER+choice('16777217:UInt32','16777219.0:Float64')), '71 73'
        yield kind+'Once', price(choice('left()', 'right()'), extra=PRODUCERS), '51 16777217 52 19'
    locals_ = 'val x <- 16777217:UInt32; val y <- 19.0:Float32; '
    protected = 'try { x } finally { (x <- 7:UInt32):void }'
    yield 'BeforeWrite', price(locals_+'if (flag) { '+protected+' } else { y }'), '16777217 19'
    yield 'BeforeCase', price(locals_+'case flag of { true -> { '+protected+' }; false -> { y } }'), '16777217 19'
    for name, other in [('Same', '19:UInt32'), ('Mixed', '19.0:Float32')]:
        caught = FORMS['Try'].replace(' A ', ' x ').replace(' B ', ' '+other+' ')
        yield 'Handler'+name, price(locals_+'if (flag) { '+caught+' } else { '+other+' }'), '16777217 19'
    for ty in ['UInt32', 'Float32', 'Line']:
        start = 'val x <- 17:'+ty+'; '
        capture = 'try { x } finally { (x <- 7:'+ty+'):void }'
        branch = 'if (flag) { '+capture+' } else { 19:'+ty+' }'
        for label, value in [('Direct', branch), ('Return', 'return '+branch),
                             ('Inferred', 'val v <- '+branch+'; v'),
                             ('Written', 'val v:'+ty+' <- '+branch+'; v')]:
            yield 'Freeze'+ty+label, price(start+value, ty, extra=LINE if ty=='Line' else ''), '17 19'
    nested = 'try { '+protected+' } finally { (x <- 9:UInt32):void }'
    yield 'TwoCleanups', price(locals_+'if (flag) { '+nested+' } else { y }'), '16777217 19'
    if not seed:
        body = 'case flag of { true -> { break '+protected+' }; false -> { y } }'
        yield 'BreakBeforeWrite', price(locals_+body), '16777217 19'
    yield 'FinallyLine', price('try { 17:Line } finally { {} }', 'Line', extra=LINE), '17 17'
    operand = 'if (flag) { left() } else { right() }'
    yield 'Cleanup', price('try { '+operand+' } finally { behave @print(81:UInt64) }', extra=PRODUCERS), '51 81 16777217 52 81 19'
    yield 'Replaced', price('try { '+operand+' } finally { if (flag) { return 16777219.0 } }', extra=PRODUCERS), '51 16777219 52 19'
    yield 'Snapshot', price('val x <- 16777217:UInt32; try { x } finally { (x <- 5:UInt32):void }'), '16777217 16777217'


def rejected():
    for kind, form in FORMS.items():
        for label, a, b, contract in [
            ('Brand', '1:Line', '1:Column', 'Line'),
            ('Plain', '1:Line', '1', 'Line'),
            ('Integer', '17:UInt32', '19.0:Float32', 'Float32'),
            ('Sign', '17:Int64', '19:UInt64', 'Int64'),
            ('Bool', 'true', '1:UInt32', 'UInt32'),
            ('Range', '255', '256', 'UInt8'),
        ]:
            for suffix, left, right in [('', a, b), ('Reverse', b, a)]:
                body = form.replace(' A ', ' '+left+' ').replace(' B ', ' '+right+' ')
                yield kind+label+suffix, price(body, contract, 'UInt64', LINE if contract == 'Line' else '')


def verify(driver):
    seed = driver.name == 'cod-seed'
    with TemporaryDirectory() as folder:
        home = Path(folder)
        (home/'.cod/packages').mkdir(parents=True)
        source = home/'__main__.cod'
        samples = list(cases(seed))
        if not seed:
            samples.extend((label, text, None) for label, text in rejected())
        for name, text, expected in samples:
            source.write_text(text)
            out = home/name
            out.mkdir()
            bc, obj = out/'app.bc', out/'app.o'
            commands = [['--translate',source,'--emit-bc',bc]] if seed else [
                ['--check-declarations',source], ['--emit-c-provider',source,out],
                ['--emit-bc',source,bc], [source,obj], ['--run',source]]
            for args in commands:
                result = run([driver,*args],cwd=home,capture_output=True,text=True,timeout=20)
                if expected is None:
                    assert result.returncode == 1 and not result.stdout, (name,result)
                    assert '__main__.cod:' in result.stderr and 'error:' in result.stderr, (name,result)
                    assert not list(out.iterdir()), (name,result)
                else:
                    assert not result.returncode and not result.stderr, (name,result)
                    assert result.stdout.split() == (expected.split() if args[0]=='--run' else []), (name,result)
            if expected is not None:
                for artifact in ([bc] if seed else [bc,obj]):
                    run([CLANG, '-O1', artifact, RUNTIME, '-o', 'app'], cwd=home, check=True)
                    result = run(['./app'],cwd=home,capture_output=True,text=True,timeout=10)
                    assert not result.returncode and not result.stderr and result.stdout.split()==expected.split(), (name,result)
            print(name, expected or 'refused')


if __name__ == '__main__':
    for path in sys.argv[1:]:
        verify(Path(path).resolve())
