"""Definite scalar supply at joins, preparation and the owning drain."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

from deferred import CLANG, ROOT, RUNTIME, HERE, execute

UNITS = (HERE / 'Units.cod').read_text()
PREFIX = UNITS.split('proc demo')[0]
READ = 'behave @print(@units)'
BEFORE = 'effect @units <- 73:UInt64'
INSTALL = BEFORE.replace('73', '78')
OTHER = INSTALL.replace('78', '82')
TAX = 'if (flag) { effect @tax <- 3:UInt64 }'
DONE = 'behave @print(91:UInt64)'
MASK = 'proc outer() -> void { effect @units <- 65:UInt64; %s; '+READ+' }\nouter();\n'
HELPERS = '''proc show() -> void { behave @print(@units) }
proc record(n:UInt64) -> void { behave @print(n) }
'''
BOUND = '''using "std:exceptions" IndexOutOfBoundsError
'''
GET = '''array Row[UInt64]:UInt64
proc get(i:UInt64) -> UInt64 {
    ref row = make Row(1:UInt64, 7:UInt64)
    return row[i]
}
'''
CALL = 'get(if (flag) { 1:UInt64 } else { 0:UInt64 })'
CATCH = 'try { %s } catch (err:const IndexOutOfBoundsError) { %s }'
CLEANUP = 'try { if (flag) { return }; '+INSTALL+' } finally { %s }'
CHOICE = 'case flag of { (true) -> { %s }; (false) -> { %s } }'
BRANCH = 'if (flag) { %s } else { %s }'
DELAY = 'defer { '+READ+' }'
TWICE = '''proc twice(here body() -> void) -> void {
    effect @units <- 81:UInt64
    body()
    effect @units <- 82:UInt64
    body()
}
'''
LOOP = 'for (i in 0 .. 2) { %s }'
CALLBACK = 'twice() { %s }'
REFUSAL = 'try { %s; '+INSTALL+' } catch (err:const OutOfMemoryError) { behave @print(86:UInt64) }'
OOM = 'using "std:exceptions" OutOfMemoryError\n'


def demo(*items, extra='', imports='', flag=True, outer=False):
    args, calls = ('flag:bool', 'demo(false); demo(true)') if flag else ('', 'demo()')
    return (imports + PREFIX + extra + 'proc demo('+args+') -> void {\n    ' +
            ';\n    '.join(items) + '\n}\n' + (MASK % calls if outer else calls+';\n'))


DEFAULTS = '''proc report(first:UInt64 {{ return @units }}, second:UInt64 { @units }) -> void {
    behave @print(first)
    behave @print(second)
}
'''


def joins():
    yield 'Tax', UNITS, '73 73'
    yield 'Module', PREFIX+'if (true) { '+INSTALL+' } else { '+OTHER+' }; '+READ+';\n', '78'
    yield 'Guard', demo('case flag of { _ | flag -> { '+INSTALL+' }; _ -> { '+OTHER+' } }', READ), '82 78'
    short = 'if (flag && if (flag) { effect @tax <- 9:UInt64; true } else { false }) { '+DONE+' }'
    yield 'Short', demo(BEFORE, short, READ), '73 91 73'
    yield 'FinallyInstall', demo('try { '+TAX+' } finally { '+INSTALL+' }', READ), '78 78'
    yield 'Replace', demo(BEFORE, 'if (flag) { '+INSTALL+' }', READ), '73 78'
    yield 'Restore', demo(BEFORE, 'if (flag) {{ '+INSTALL+' }}', READ), '73 73'
    yield 'Helper', demo(BEFORE, TAX, 'show()', extra=HELPERS), '73 73'
    yield 'Increment', demo(BEFORE, TAX, 'effect @units <- @units + 1:UInt64', READ), '74 74'
    yield 'New', demo(BEFORE, TAX, OTHER, READ), '82 82'
    yield 'Independent', demo(BEFORE, TAX, 'defer record(@units)', 'defer show()', INSTALL,
                              DONE, extra=HELPERS), '91 78 73 91 78 73'
    for label, form in [('If', BRANCH), ('Case', CHOICE)]:
        yield label+'Fresh', demo(form % (INSTALL, OTHER), READ), '82 78'
        yield label+'Helper', demo(form % (INSTALL, OTHER), 'show()', extra=HELPERS), '82 78'
        yield label+'Return', demo(form % ('return', INSTALL), READ), '78'
        yield label+'Sibling', demo(BEFORE, form % (INSTALL, READ), DONE), '73 91 91'
        yield label+'Outer', demo(form % (INSTALL, OTHER), READ, outer=True), '82 78 65'
    yield 'CaseBreak', demo(CHOICE % (INSTALL+'; break', OTHER), READ), '82 78'
    scan = 'case flag of { _ -> { '+INSTALL+'; fallthrough }; (true) -> { '+READ+' }; (false) -> { '+READ+' } }'
    yield 'Scan', demo(scan, READ), '78 78 78 78'
    attempt = 'effect @units <- '+CALL
    yield 'Throwing', demo(BEFORE, CATCH % (attempt, READ), READ, imports=BOUND, extra=GET), '7 73 73'
    yield 'Handler', demo(CATCH % (attempt, OTHER), READ, imports=BOUND, extra=GET), '7 82'
    yield 'After', demo(CATCH % (INSTALL+'; '+CALL+':void', READ), READ, imports=BOUND, extra=GET), '78 78 78'
    yield 'Cleanup', demo(CLEANUP % DONE, READ), '91 78 91'
    yield 'Pending', demo(BEFORE, CLEANUP % READ, READ), '78 78 73'


def pending_exits(outer):
    """An action registered in finally runs on both normal and abrupt paths."""
    for tag, action in [('Block', DELAY), ('Call', 'defer show()')]:
        def protected(body):
            return 'try { '+body+' } finally { '+action+' }'

        def program(*items, **kwargs):
            return demo(*items, outer=outer, extra=HELPERS+kwargs.pop('extra', ''), **kwargs)

        transfer = protected('if (flag) { return }')
        yield tag+'Return', program(transfer, INSTALL, DONE), '91 78 65 65'
        yield tag+'BeforeExit', program(protected('if (flag) { return }; '+INSTALL), DONE), '91 78 65 65'
        resumed = protected('if (flag) { fallthrough }')
        scan = 'case flag of { _ -> { '+resumed+' }; _ -> { return } }'
        yield tag+'Scan', program(scan, INSTALL, DONE), '91 78 65 65'
        broken = protected('if (flag) { break }')
        stop = 'case flag of { _ -> { '+broken+'; '+INSTALL+' } }'
        yield tag+'Break', program(stop, DONE), '91 78 91 65 65'
        caught = CATCH % (protected(CALL+':void')+'; '+INSTALL, 'behave @print(86:UInt64)')
        yield tag+'Throw', program(caught, DONE, imports=BOUND, extra=GET), '91 78 86 91 65 65'


def drains():
    # The prefix proves availability. The write must still select the
    # live target at cleanup and the earlier block sees that write.
    cell = 'ref symbol @cell:UInt64 in O forall [owner O];\n'
    for label, write in [('Direct', 'defer { @cell <- 59:UInt64 }'),
                         ('Once', 'for (i in 0 .. 1) { defer { @cell <- 59:UInt64 } }')]:
        yield 'Target'+label, demo('val a <- 17:UInt64', 'val b <- 41:UInt64', 'effect @cell = a',
                                   'defer { behave @print(a); behave @print(b) }', write,
                                   'if (flag) { effect @cell = b }', extra=cell), '59 41 17 59'
    invoice = (HERE/'Invoice.cod').read_text().replace('defer record(@units);',
                 'defer record(@units); defer { record(@units) };').replace(
                     '    record(@units)\n}', '    record(@units)\n    effect @units <- 79:UInt64\n}')
    yield 'Invoice', invoice, '78 81 73 79 81'
    yield 'Local', invoice.replace('invoice() {', 'invoice() {{').replace('    }\n    record(billed)',
                                                                            '    }}\n    record(billed)'), '78 81 81 81 73'
    yield from pending_exits(True)
    tail = 'try { if (flag) { return } } finally { '+DELAY+' }'
    yield 'Existing', demo(BEFORE, tail, INSTALL, DONE), '91 78 73'
    yield 'ProvidedExit', demo(tail.replace('return', OTHER+'; return'), INSTALL, DONE), '91 78 82'
    yield 'CleanupLocal', demo(tail.replace(DELAY, DELAY+'; '+INSTALL), DONE), '91 78 78'
    yield 'Resumption', demo('try { } finally { '+DELAY+' }', INSTALL, DONE), '91 78 91 78'
    yield 'Conditional', demo('if (flag) { '+DELAY+'; effect @units <- 84:UInt64 }', DONE), '91 91 84'
    yield 'Following', demo('if (flag) { '+DELAY+' }', INSTALL, DONE), '91 91 78'
    yield 'Pair', demo('if (flag) { defer show(); '+DELAY+'; '+INSTALL+' }', DONE, extra=HELPERS), '91 91 78 78'
    yield 'DelayedJoin', demo('defer { {{ '+BRANCH % (INSTALL, OTHER)+'; '+READ+' }} }', DONE), '91 82 91 78'
    yield 'LocalInstall', demo('twice() {{ '+INSTALL+'; '+DELAY+' }}', DONE, flag=False, extra=TWICE), '78 78 91'
    yield 'TwoClocks', demo(BEFORE, CALLBACK % ('defer record(@units); '+DELAY), INSTALL, DONE,
                            flag=False, extra=TWICE+HELPERS), '91 78 82 78 81'
    yield 'DelayedScope', demo('defer { {{ effect @units <- 84:UInt64; '+READ+' }} }', DONE, flag=False), '91 84'
    for tag, form in [('Range', LOOP), ('Supplier', CALLBACK)]:
        yield tag+'Acquire', demo(BEFORE, REFUSAL % (form % DELAY), DONE, imports=OOM,
                                  extra=TWICE, flag=False), '91 78 78'
    for tag, form, prepared, later in [
            ('Plain', '%s', '73', '91 78'), ('Range', LOOP, '73 73', '91 78 78'),
            ('Supplier', CALLBACK, '81 82', '91 78 78'), ('Local', 'twice() {{ %s }}', '81 82', '81 82 91'),
            ('Inner', 'twice() { {{ %s }} }', '81 82', '81 82 91'),
            ('Block', '{{ %s }}', '73', '73 91'), ('Each', LOOP % '{{ %s }}', '73 73', '73 73 91'),
            ('Nested', 'twice() {{ '+LOOP+' }}', '81 81 82 82', '81 81 82 82 91')]:
        early = '91 '+' '.join(reversed(prepared.split())) if later.startswith('91') else later
        for label, action, trace in [('Read', READ, prepared+' 91'), ('Prepared', 'defer record(@units)', early),
                                     ('Delayed', DELAY, later), ('Execute', 'defer show()', later),
                                     ('Helper', 'defer { show() }', later),
                                     ('Argument', 'defer { record(@units) }', later)]:
            yield tag+label, demo(BEFORE, form % action, INSTALL, DONE, extra=HELPERS+TWICE, flag=False), trace


def missing():
    for name, text, _ in pending_exits(False):
        yield name, text
    yield 'BeforeDefault', demo('defer report()', INSTALL, extra=DEFAULTS)
    yield 'OnlyReceiverCall', demo(CALLBACK % 'defer show()', DONE, extra=HELPERS+TWICE, flag=False)
    yield 'GuardMiss', demo('case flag of { _ | flag -> { '+INSTALL+' } }', READ)
    yield 'ScanRestore', demo('case flag of { _ -> {{ '+INSTALL+'; fallthrough }}; _ -> { '+READ+' } }')
    yield 'ShortMiss', demo('if (flag && if (flag) { '+INSTALL+'; true } else { '+INSTALL+'; false }) { '+DONE+' }', READ)
    yield 'EarlyReturn', demo(DELAY, 'if (flag) { return }', INSTALL)
    yield 'NoElse', demo('if (flag) { '+INSTALL+' }', READ)
    yield 'NoMatch', demo('case flag of { (true) -> { '+INSTALL+' } }', READ)
    yield 'Early', demo(CHOICE % ('break', INSTALL), READ)
    yield 'InnerOnly', demo('{{ '+INSTALL+' }}', READ)
    yield 'Self', demo('effect @units <- @units + 1:UInt64', READ)
    yield 'Unrelated', demo(TAX, READ)
    for label, form in [('If', BRANCH), ('Case', CHOICE)]:
        yield label+'One', demo(form % (INSTALL, READ))
        yield label+'Other', demo(form % (READ, INSTALL))
        yield label+'Need', demo(form % (INSTALL, DONE), 'show()', extra=HELPERS)
    yield 'Throwing', demo(CATCH % ('effect @units <- '+CALL, READ), READ, imports=BOUND, extra=GET)
    yield 'Late', demo(CATCH % (CALL+':void; '+INSTALL, READ), READ, imports=BOUND, extra=GET)
    yield 'Pending', demo(CLEANUP % READ, READ)
    yield 'EarlyArgument', demo('defer record(@units)', INSTALL, extra=HELPERS)
    yield 'Temporary', demo(DELAY, '{{ '+INSTALL+' }}')
    yield 'OnlyReceiver', demo(CALLBACK % DELAY, DONE, extra=TWICE, flag=False)
    for tag, form in [('Range', LOOP), ('Supplier', CALLBACK)]:
        yield tag+'Fail', demo(REFUSAL % (form % DELAY), DONE, imports=OOM, extra=TWICE, flag=False)


def verify(driver):
    trusted = driver.name == 'cod-seed'
    # The seed accepts only a direct terminal case fallthrough.
    scans = ('BlockScan', 'CallScan')
    positive = [*joins(), *drains()]
    tests = [row for row in positive if row[0] not in scans]
    if not trusted:
        tests.extend(row for row in positive if row[0] in scans)
        tests.append(('Defaults', demo(BEFORE, TAX, 'defer report()', INSTALL, extra=DEFAULTS), '73 78 73 78'))
        tests.append(('LateDefault', demo('defer report(9:UInt64)', INSTALL, extra=DEFAULTS), '9 78 9 78'))
        tests.extend((name, text, None) for name, text in missing())
    verify_cases(driver, tests, {})


def verify_cases(driver, tests, probes, diagnostics=None, moves=None):
    trusted = driver.name == 'cod-seed'
    with TemporaryDirectory() as folder:
        home = Path(folder)
        (home/'.cod/packages').mkdir(parents=True)
        source = home/'__main__.cod'
        run([CLANG, '-I', ROOT/'booter/shared', '-c', HERE/'observe_defer.c', '-o', 'observe.o'],
            cwd=home, check=True)
        if moves:
            observer = ROOT/'workloads/level-3/fixity-expressions/observe_move.c'
            run([CLANG, '-DTRACE_MOVES', '-c', observer, '-o', 'move.o'], cwd=home, check=True)
        for index, (name, text, trace) in enumerate(tests):
            source.write_text(text)
            out = home/str(index)
            out.mkdir()
            bc = out/'app.bc'
            obj = out/'app.o'
            if trusted:
                run([driver, '--translate', source, '--emit-bc', bc], cwd=home, check=True)
            else:
                for args in [['--check-declarations', source], ['--emit-c-provider', source, out],
                             ['--emit-bc', source, bc], [source, obj], ['--run', source]]:
                    result = run([driver, *args], cwd=home, capture_output=True, text=True, timeout=20)
                    if trace is None:
                        error = (diagnostics or {}).get(name, 'scalar symbol supply is unproved')
                        assert result.returncode == 1 and error in result.stderr, (name, result)
                        assert source.name+':' in result.stderr, (name, result)
                        assert not result.stdout and not any(out.iterdir()), (name, result)
                    else:
                        assert result.returncode == 0 and not result.stderr, (name, result)
                        assert result.stdout.split() == (trace.split() if args[0]=='--run' else []), (name, result)
            if trace is None:
                print(name, 'refused')
                continue
            for artifact in ([bc] if trusted else [bc, obj]):
                run([CLANG, '-O1', artifact, RUNTIME, '-o', 'app'], cwd=home, check=True)
                execute(home, trace)
                if moves:
                    run([CLANG, '-O1', artifact, 'move.o', RUNTIME, '-Wl,--wrap=mremap', '-o', 'app'],
                        cwd=home, check=True)
                    execute(home, trace, records='large move '*moves[name])
            print(name, trace)
            if name in probes or name.endswith('Acquire'):
                run([CLANG, '-O1', bc, 'observe.o', RUNTIME, '-Wl,--wrap=cod_lang_defer_allocate',
                     '-Wl,--wrap=cod_lang_defer_free', '-o', 'app'], cwd=home, check=True)
                count, first, second = probes.get(name, (2, '86 91', '86 91 73'))
                normal = 'allocate '*count+'free '*count
                execute(home, trace, 0, normal)
                execute(home, first, 1, 'fail')
                execute(home, second, 2, 'allocate fail free' if count > 1 else normal)
                print(name, 'first '+first+', second '+second)


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed','build/bin/cod-booter','build/checked/bin/cod-booter']:
        verify(Path(path).resolve())
