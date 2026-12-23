"""Keep pending effect needs with the exits that can reach the drain."""
from pathlib import Path
import sys

from supply import DELAY, DONE, INSTALL, OTHER, READ, HELPERS, OOM, BOUND, GET, CALL, demo, verify_cases

CATCH = ' catch (err:const OutOfMemoryError) { behave @print(86:UInt64) }'
FINALLY = ' finally { '+INSTALL+' }'
PROBES = {}


def positive(seed):
    def program(*items):
        return demo(*items, extra=HELPERS)

    for tag, action in [('Block', DELAY), ('Call', 'defer show()')]:
        branch = 'try { '+action+'; if (flag) { return } }'
        yield tag+'Return', program(branch+FINALLY, DONE), '91 78 78'
        yield tag+'After', program(branch+FINALLY, OTHER, DONE), '91 82 78'
        yield tag+'Normal', program('try { '+action+' }'+FINALLY, DONE), '91 78 91 78'
        yield tag+'Later', program('try { '+action+' } finally { {} }', INSTALL, DONE), '91 78 91 78'
        yield tag+'Fixed', program(action, 'case flag of { _ -> { break } }', INSTALL, DONE), '91 78 91 78'
        yield tag+'Break', program('case flag of { _ -> { '+action+'; break } }', INSTALL, DONE), '91 78 91 78'
        start = 'case flag of { _ -> { '+action+'; fallthrough }; '
        yield tag+'Scan', program(start+'_ -> { '+INSTALL+' } }', DONE), '91 78 91 78'
        yield tag+'Guard', program(start+'_ | flag -> { '+INSTALL+' }; _ -> { '+OTHER+' } }', DONE), '91 82 91 78'
        conditional = start.replace('_ ->', '_ | flag ->')
        yield tag+'Conditional', program(conditional+'_ -> { '+INSTALL+' } }', DONE), '91 91 78'
        for kind, loop in [('While','while (flag) { break }'), ('For','for (i in 0 .. 2) { continue }'),
                           ('Group','for (i in (0 .. 2)) { break }'), ('Zero','for (i in 0 .. 0) { return }')]:
            yield tag+kind, program(action, loop, INSTALL, DONE), '91 78 91 78'
    if not seed:
        yield 'Resume', program('case flag of { _ -> { try { fallthrough }'+FINALLY+' }; _ -> { '+READ+' } }'), '78 78'
        yield 'RegisterScan', program('case flag of { _ -> { try { fallthrough } finally { '+DELAY+' } }; _ -> { '+INSTALL+' } }', DONE), '91 78 91 78'
    yield 'RegisterBreak', program('case flag of { _ -> { try { break } finally { '+DELAY+' } } }', INSTALL, DONE), '91 78 91 78'
    yield 'Replacing', program('case flag of { _ -> { try { '+DELAY+'; return } finally { break } } }', INSTALL, DONE), '91 78 91 78'
    yield 'FullScope', program('for (i in (0 .. 2)) { {{ '+DELAY+'; '+INSTALL+' }}; continue }', DONE), '78 78 91 78 78 91'

    for label, transfer, trace in [('Break','break','91 78'), ('Continue','continue','91 78 78')]:
        body = 'for (i in 0 .. 2) { '+DELAY+'; try { '+transfer+' } finally { {} } }'
        yield 'Loop'+label, demo('try { '+body+' }'+FINALLY, DONE, flag=False), trace
    yield 'One', demo('for (i in 0 .. 1) { '+DELAY+'; continue }', INSTALL, DONE, flag=False), '91 78'
    yield 'GroupedOne', demo('for (i in (0 .. 1)) { '+DELAY+'; continue }', INSTALL, DONE, flag=False), '91 78'
    for label, loop in [('False', 'while (false)'), ('Empty', 'for (i in (0 .. 0))')]:
        yield label, demo(loop+' { '+DELAY+'; continue }', DONE, flag=False), '91'
    yield 'NoElse', demo('for (i in 0 .. 1) { '+DONE+' } else { '+DELAY+' }', flag=False), '91'
    yield 'StopInstalled', program('case flag of { _ -> { try { break }'+FINALLY+' } }', READ), '78 78'
    yield 'WhileStopped', program('while (true) { '+DELAY+'; break }', INSTALL, DONE), '91 78 91 78'
    yield 'GuardedExit', program('case flag of { _ -> { '+DELAY+'; if (flag) { break }; '+OTHER+' } }', INSTALL, DONE), '91 78 91 78'
    yield 'OnlySecond', demo('try { for (i in 0 .. 2) { '+DELAY+'; continue }; '+INSTALL+
        ' } catch (err:const IndexOutOfBoundsError) { return } catch (other:const OutOfMemoryError) { '+OTHER+
        ' }', DONE, imports=BOUND+OOM), '91 78 78 91 78 78'
    yield 'CatchAndLeave', demo('try { '+DELAY+'; '+CALL+':void } catch (err:const IndexOutOfBoundsError) { return }'+FINALLY,
                                DONE, imports=BOUND, extra=GET), '91 78 78'
    yield 'InsideCatch', demo('try { '+CALL+':void } catch (err:const IndexOutOfBoundsError) { '+DELAY+' }'+FINALLY,
                              DONE, imports=BOUND, extra=GET), '91 91 78'
    yield 'InnerTry', program('try { try { '+DELAY+'; if (flag) { return } } finally { '+DONE+' } }'+FINALLY), '91 78 91 78'


def repeated():
    for tag, header in [('Range', 'for (i in 0 .. 2)'), ('Grouped','for (i in (0 .. 2))'),
                        ('Array','for (i in [0:UInt64, 1:UInt64])'), ('While','while (n < 2)')]:
        before = ['val n <- 0:UInt64'] if tag == 'While' else []
        step = 'n <-:+ 1; ' if before else ''
        for kind, action in [('Block', DELAY), ('Call', 'defer show()')]:
            trial = 'try { '+header+' { '+step+action+'; continue }'
            success = trial+'; '+INSTALL+' }'+CATCH
            def program(body, outer=False):
                return demo(*before, body, DONE, extra=HELPERS, imports=OOM, flag=False, outer=outer)
            name = tag+kind
            PROBES[name+'Finally'] = (2, '86 91', '86 91 78')
            yield name+'Finally', program(trial+' }'+CATCH+FINALLY), '91 78 78'
            PROBES[name+'Catch'] = (2, '91', '91 82')
            yield name+'Catch', program(success.replace('behave @print(86:UInt64)', OTHER)), '91 78 78'
            PROBES[name+'Exit'] = (1, '86 91', '91 78')
            yield name+'Exit', program(success.replace('continue', 'break')), '91 78'
            PROBES[name+'Outer'] = (2, '86 91 65', '86 91 65 65')
            yield name+'Outer', program(success, True), '91 78 78 65'
            yield name+'Missing', program(success), None

    prepared = 'try { for (i in 0 .. 2) { defer record(i); '+DELAY+'; continue } }'+CATCH+FINALLY
    PROBES['Argument'] = (4, '86 91', '86 91 0')
    yield 'Argument', demo(prepared, DONE, imports=OOM, extra=HELPERS, flag=False), '91 78 1 78 0'
    earlier = 'try { for (i in 0 .. 2) { '+DELAY+'; break } }'+CATCH+FINALLY
    PROBES['Prior'] = (1, '86 91 78', '91 78 78')
    yield 'Prior', demo(DELAY, earlier, DONE, imports=OOM, flag=False), '91 78 78'


    for label, loop in [('Sites', 'for (i in 0 .. 2) { '+DELAY+'; '+DELAY+'; break }'),
                        ('OuterLoop', 'for (j in 0 .. 2) { for (i in 0 .. 1) { '+DELAY+'; break } }')]:
        PROBES[label] = (2, '91', '91 82')
        yield label, demo('try { '+loop+'; '+INSTALL+' }'+CATCH.replace('behave @print(86:UInt64)', OTHER),
                          DONE, imports=OOM, flag=False), '91 78 78'


def cursors():
    source = (Path(__file__).resolve().parents[1] / 'array-size-iteration' / 'Custom.cod').read_text()
    source = source.replace('data Notes {', 'val symbol @units:UInt64;\n'+OOM+
                            'using "std:exceptions" AssertionFailedError\ndata Notes {')
    loop = 'for (item in list) { '+DELAY+'; continue }'
    catches = CATCH.replace('behave @print(86:UInt64)', OTHER)+' catch (e:const AssertionFailedError) { behave @print(86) }'
    body = 'try { '+loop+'; '+INSTALL+' }'+catches
    for kind, value, prefix in [('Test', '20', '10 20 30 40 20'), ('Current', '30', '10 20 30 40 20 30'),
                                ('Advance', '40', '10 20 30 40')]:
        operation = 'behave @print('+value+')'
        guard = 'assert self.pos != 0' if kind == 'Advance' else 'assert self.pos == 0'
        caller = source.replace(operation, operation+'; '+guard+';').replace(
            'for (item in list) { behave @print(item) }', body+'; '+DONE)
        name = 'Cursor'+kind
        yield name+'Missing', caller, None
        yield name+'Outer', caller.replace('test();', 'proc outer() -> void { effect @units <- 65; test() }\nouter();'), prefix+' 86 91 65'
        yield name+'Finally', caller.replace(body, 'try { '+loop+' }'+catches+FINALLY), prefix+' 86 91 78'
        yield name+'Break', caller.replace('continue', 'break'), '10 20 30 91 78'
        if kind == 'Test':
            prior = caller.replace(body, DELAY+'; '+body).replace('continue', 'break').replace(guard, 'assert self.pos != 0')
            yield 'CursorPrior', prior, None
            yield 'CursorEarly', prior.replace('test();', 'proc outer() -> void { effect @units <- 65; test() }\nouter();'), '10 20 86 91 65'
    PROBES['CursorSites'] = (2, '10 20 30 91', '10 20 30 91 82')
    yield 'CursorSites', caller.replace('continue', DELAY+'; break'), '10 20 30 91 78 78'


def negative():
    yield 'ThrowsInHandler', demo('try { for (i in 0 .. 2) { '+DELAY+'; continue }; '+INSTALL+
        ' } catch (err:const OutOfMemoryError) { '+CALL+':void } catch (other:const IndexOutOfBoundsError) { '+
        OTHER+' }', INSTALL, imports=BOUND+OOM, extra=GET)
    yield 'OnePrior', demo(DELAY, 'for (i in (0 .. 1)) { '+DELAY+'; continue }', INSTALL)
    yield 'ScanReturn', demo('case flag of { _ -> { '+DELAY+'; try { fallthrough } finally { return } }; _ -> { '+INSTALL+' } }')
    yield 'OtherHandler', demo('try { for (i in 0 .. 2) { '+DELAY+'; continue }; '+INSTALL+
                               ' } catch (err:const IndexOutOfBoundsError) { '+OTHER+' }', imports=BOUND)
    yield 'FixedReturn', demo(DELAY, 'while (flag) { return }', INSTALL)
    yield 'Skipped', demo('for (i in 0 .. 0) { '+DELAY+' }', READ)
    yield 'ScanMiss', demo('case flag of { _ -> { '+DELAY+'; fallthrough }; _ | flag -> { '+INSTALL+' } }')
    yield 'OnlyInner', demo('try { '+DELAY+' } finally { {{ '+INSTALL+' }} }')
    yield 'Earlier', demo(DELAY, 'try { for (i in 0 .. 2) { '+DELAY+'; break }; '+INSTALL+' }'+CATCH, imports=OOM)
    yield 'TwoSites', demo('try { for (i in 0 .. 2) { '+DELAY+'; '+DELAY+'; break }; '+INSTALL+' }'+CATCH, imports=OOM)
    yield 'Enclosing', demo('try { for (j in 0 .. 2) { for (i in 0 .. 2) { '+DELAY+'; break } }; '+INSTALL+' }'+CATCH, imports=OOM)
    yield 'Prepared', demo('for (i in 0 .. 2) { defer record(@units); break }', INSTALL, extra=HELPERS)
    yield 'ReplaceReturn', demo('case flag of { _ -> { try { '+DELAY+'; break } finally { return } } }', INSTALL)
    yield 'LoopReturn', demo('try { for (i in 0 .. 2) { '+DELAY+'; try { continue } finally { return } }; '+INSTALL+' }'+CATCH, imports=OOM)
    yield 'CatchReturn', demo('try { '+DELAY+'; '+CALL+':void } catch (err:const IndexOutOfBoundsError) { return }', INSTALL, imports=BOUND, extra=GET)
    yield 'ThrowsBeforeInstall', demo('try { try { '+DELAY+' } finally { effect @units <- '+CALL+' } } catch (err:const IndexOutOfBoundsError) { return }', imports=BOUND, extra=GET)
    yield 'Local', demo('for (i in 0 .. 2) { {{ '+DELAY+' }}; break }', INSTALL)


def cases(seed):
    yield from positive(seed)
    for name, text, trace in (*repeated(), *cursors()):
        if not seed or trace is not None:
            yield name, text, trace
    if not seed:
        for name, text in negative():
            yield name, text, None


if __name__ == '__main__':
    for path in sys.argv[1:]:
        driver = Path(path).resolve()
        verify_cases(driver, list(cases(driver.name=='cod-seed')), PROBES)
