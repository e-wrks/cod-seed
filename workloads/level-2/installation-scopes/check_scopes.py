"""An installation needs a full scope. Supplying a callback does not add one."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'array-element-loan'))
from check import verify_cases

INVOICE = (HERE / 'Invoice.cod').read_text()
HEAD = INVOICE[:INVOICE.index('proc invoice')]
INSTALL = 'effect @units <- 78:UInt64'
REPORT = INSTALL + '; record(@units)'
SAMPLE = 'proc sample() -> void { ' + REPORT + ' }\n'
TWICE = '''proc twice(here body(i:UInt64) -> void) -> void {
    effect @units <- 81:UInt64
    body(1:UInt64)
    record(@units)
    effect @units <- 82:UInt64
    body(1:UInt64)
    record(@units)
}
'''
RELAY = 'proc relay(here next(i:UInt64) -> void) -> void { twice(next) }\n'
BOTTOM = 'here symbol @reject() -> ⊥;\n'
BIND = 'effect @reject = () => { return 89:UInt64 }'


def demo(body, helpers=''):
    return HEAD + helpers + '''proc demo() -> void {
    effect @units <- 73:UInt64;
    ''' + body + '''
    record(@units)
}
demo();
'''


def invoice(body, inline=False):
    head = INVOICE[:INVOICE.index('invoice() {')]
    tail = INVOICE[INVOICE.index('    record(billed)'):]
    call = 'invoice(() => { '+body+' })' if inline else 'invoice() { '+body+' }'
    return head+call+'\n'+tail


def bottom(body):
    return HEAD + BOTTOM + '''proc run_job() -> UInt64 {
    effect @units <- 73:UInt64;
    effect @reject = () => { ''' + body + '''; return @units }
    behave @reject()
}
behave @print(run_job());
'''


def accepted(seed):
    yield 'Invoice', INVOICE, '78 81 73 81'
    yield 'Inline', invoice('defer record(@units); {{ '+REPORT+' }}', True), '78 81 73 81'
    yield 'Helper', invoice('defer record(@units); sample()').replace('proc invoice', SAMPLE+'proc invoice'), '78 81 73 81'
    yield 'Group', demo('{ '+REPORT+' };'), '78 78'
    visit = 'record(@units); {{ '+REPORT+' }}'
    for name, loop in [('For', 'for (i in 0 .. 2)'), ('Grouped', 'for (i in (0 .. 2))'),
                       ('Array', 'for (i in [1, 2])')]:
        yield name, demo(loop+' { '+visit+' };'), '73 78 73 78 73'
    yield 'While', demo('val n <- 0:UInt64; while (n < 2) { n <-:+ 1; '+visit+' };'), '73 78 73 78 73'
    yield 'Empty', demo('for (i in 0 .. 0) { record(0) } else { '+visit+' };'), '73 78 73'
    yield 'Break', demo('for (i in (0 .. 2)) { '+visit+'; break };'), '73 78 73'
    yield 'Continue', demo('for (i in (0 .. 2)) { '+visit+'; continue };'), '73 78 73 78 73'
    yield 'Double', demo('twice() (i) => {{ '+REPORT+' }}', TWICE), '78 81 78 82 73'
    for name, call in [('Twice', 'twice'), ('Relay', 'relay')]:
        for kind, work in [('Inner', '{{ '+REPORT+' }}'), ('Helper', 'sample()')]:
            body = call+'() (i) => { defer record(@units); '+work+' }'
            yield name+kind, demo(body, SAMPLE + TWICE + (RELAY if call == 'relay' else '')), '78 81 78 82 73 82 81'
    delayed = '''defer { record(@units) }
    defer { {{ ''' + REPORT + ''' }} }'''
    yield 'Delayed', demo(delayed).replace('record(@units)\n}', 'record(91:UInt64)\n}'), '91 78 73'
    yield 'Prepared', demo('defer record({ '+INSTALL+'; @units });'), '78 78'
    yield 'Named', demo('effect proc @step() -> UInt64 { '+INSTALL+'; return @units }; record(behave @step())',
                        'proc symbol @step() -> UInt64;\n'), '78 73'
    yield 'ReadOnly', demo('twice() (i) => { record(@units) }', TWICE), '81 81 82 82 73'
    throw = 'for (i in 0 .. 1) { {{ '+REPORT+'; throw IndexOutOfBoundsError(1:UInt64, 0:UInt64) }} }'
    yield 'Throw', 'using "std:exceptions" IndexOutOfBoundsError\n'+demo(
        'try { '+throw+' } catch (err:const IndexOutOfBoundsError) { record(@units) };'), '78 73 73'
    yield 'Mutation', demo('val total <- 0:UInt64; for (i in 0 .. 2) { total <-:+ @units }; record(total)'), '146 73'
    yield 'DeferOrder', demo('for (i in 0 .. 2) { defer record(i) };'), '73 1 0'
    yield 'Early', demo('for (i in 0 .. 2) { {{ '+REPORT+'; return }}; return };'), '78'
    if not seed:
        yield 'EffectReturn', (HERE.parent / 'callback-transfers/Destinations.cod').read_text(), '41 42'
        yield 'BottomRead', bottom('record(@units)'), '73 73'
        yield 'Bottom', bottom('{{ '+REPORT+' }}'), '78 73'


def rejected():
    loop = 'for (i in 0 .. 0) { '+REPORT+' };'
    yield 'Never', demo(loop)
    yield 'While', demo('while (false) { '+REPORT+' };')
    yield 'Else', demo('for (i in 0 .. 1) { record(i) } else { '+REPORT+' };')
    yield 'Skipped', demo(loop.replace(REPORT, 'if (false) { { '+REPORT+' } }'))
    yield 'Trailing', invoice(REPORT)
    yield 'Inline', invoice(REPORT, True)
    yield 'Case', invoice('case true of { true -> { '+REPORT+' } false -> { record(0) } }')
    yield 'SkippedHere', invoice('if (false) { '+REPORT+' }')
    yield 'Uncalled', invoice(REPORT).replace('    report()\n', '')
    yield 'Traversal', demo('twice() (i) => { '+REPORT+' }', TWICE)
    yield 'Forwarded', demo('relay() (i) => { '+REPORT+' }', TWICE+RELAY)
    yield 'Delayed', demo('defer { '+REPORT+' }')
    yield 'Procedure', demo(loop.replace(REPORT, 'effect proc @step() -> UInt64 { return 78:UInt64 }'),
                            'proc symbol @step() -> UInt64;\n')
    yield 'BottomBody', bottom(REPORT)
    yield 'BottomInstall', HEAD + BOTTOM + 'proc demo() -> UInt64 { '+loop.replace(REPORT, BIND)+' return 0 }\nrecord(demo());\n'
    yield 'ValueCallback', HEAD + '''proc compute(here read() -> UInt64) -> UInt64 { return read() }
proc client() -> UInt64 { return compute(() => { effect @units <- 78:UInt64; return @units }) }
behave @print(client());
'''
    declarations = [
        ('Reference', 'ref symbol @cell:UInt64 in O forall[owner O];', 'val n <- 17:UInt64;', 'effect @cell = n'),
        ('View', 'view Cell { val a:UInt64 }\nview symbol @slot:Cell;\nfunc init() -> Cell { return { 17:UInt64 -> a } }',
         'view v := init();', 'effect @slot = v'),
        ('Handle', 'handle type Session;\nsymbol @session:own handle Session;\nproc "C" Session();',
         '', 'effect @session <- make own handle Session()'),
        ('Activate', 'proc symbol @step() -> UInt64;\nproc @step() -> UInt64 { return 3:UInt64 }', '', 'effect proc @step'),
    ]
    for name, decl, init, install in declarations:
        yield name, demo(init + '\n    ' + loop.replace(REPORT, install), decl+'\n')
    proc = 'effect proc @step() -> UInt64 { return 78:UInt64 }'
    yield 'DelayedHandler', demo('defer { '+proc+' }', 'proc symbol @step() -> UInt64;\n')
    yield 'HereHandler', 'proc symbol @step() -> UInt64;\n'+invoice(proc)
    yield 'Array', demo('for (i in [1, 2]) { '+REPORT+' };')
    yield 'LoopCase', demo(loop.replace(REPORT, 'case true of { true -> { '+REPORT+' } false -> { record(0) } }'))
    yield 'Nested', invoice('twice() (i) => { '+REPORT+' }').replace('proc invoice', TWICE+'proc invoice')
    yield 'AttachedElse', demo('for (i in 0 .. 0) { record(i) } else { if (false) { '+REPORT+' } };')
    yield 'AfterExit', demo(loop.replace(REPORT, 'return; '+REPORT))


def check_rejections(driver, seed):
    with TemporaryDirectory() as directory:
        home = Path(directory)
        (home/'.cod/packages').mkdir(parents=True)
        source = home/'__main__.cod'
        for name, text in rejected():
            source.write_text(text)
            out = home/name
            out.mkdir()
            modes = [['--translate', source, '--emit-bc', out/'app.bc']] if seed else [
                ['--check-declarations', source], ['--emit-c-provider', source, out],
                ['--emit-bc', source, out/'app.bc'], [source, out/'app.o'], ['--run', source]]
            site = text.rindex('effect ')
            line = text.count('\n', 0, site) + 1
            for operands in modes:
                result = run([driver, *operands], cwd=home, capture_output=True, text=True, timeout=20)
                assert result.returncode == (2 if seed else 1), (name, result)
                assert not result.stdout and not any(out.iterdir()), (name, result)
                assert f'__main__.cod:{line}:' in result.stderr, (name, result)
                assert 'effect installation' in result.stderr and '{{ ... }}' in result.stderr, (name, result)
            print(name, 'rejected', line)


if __name__ == '__main__':
    for tool in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        driver = Path(tool).resolve()
        seed = driver.name == 'cod-seed'
        verify_cases(driver, ((name, text, trace, 0) for name, text, trace in accepted(seed)), [])
        check_rejections(driver, seed)
