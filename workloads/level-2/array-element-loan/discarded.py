"""Discarding a loan leaves required reads, evaluation and cleanup intact."""
from pathlib import Path
import sys

from check import verify_cases


BASE = Path(__file__).with_name('DiscardedPointer.cod').read_text()
PRESENT = BASE.replace('= null;', '= make UInt64 in r { 41:UInt64 };')


def cases():
    def use(text, statement):
        return text.replace('    p;', '    ' + statement)

    for name, statement in [
        ('Bare', 'p;'), ('Explicit', 'p:void;'), ('Grouped', '(p);'),
        ('Copied', 'ptr q:UInt64 in r = p; q;'),
        ('Taken', 'if (true) { p; };'), ('Skipped', 'if (false) { p; };'),
        ('Case', 'case true of { true -> { p; } false -> { p; } };'),
        ('Visited', 'for (i in 0 .. 1) { p };'),
        ('Empty', 'for (i in 0 .. 0) { p };'),
        ('Fallback', 'for (i in 0 .. 0) { p } else { p };'),
    ]:
        yield name, use(BASE, statement), '91', 0

    effects = 'val symbol @units:UInt64;\n' + BASE
    loop = '''effect @units <- 73:UInt64
    for (i in 0 .. 1) { {{ effect @units <- 78:UInt64; behave @print(@units) }}; p };'''
    yield 'Iteration', use(effects, loop), '78 91', 0

    cleared = 'data Cell { item:UInt64 }\narray Rows[UInt64]:Cell\n' + BASE.replace(
        'ptr p:UInt64 in r = null;',
        'ref rows = make Rows(2, make Cell { item <- 41 }) in r\n    ptr p:UInt64 in r = rows[1].item;')
    yield 'Cleared', use(cleared, '(p = null):void; p;'), '91', 0
    formal = 'proc ignore(ptr q:UInt64 in O) -> void forall[owner O] { q; return }\n'
    yield 'Formal', use(BASE, 'ignore(p);').replace('proc demo', formal + 'proc demo'), '91', 0

    handler = '''try { (p:UInt64):void }
    catch (err:const NullPointerException) { behave @print(81:UInt64) };'''
    exceptions = 'using "std:exceptions" NullPointerException\n'
    yield 'Read', exceptions + use(BASE, handler), '81 91', 0
    write = 'try { (p <- 59:UInt64):void; behave @print(p:UInt64) }'
    yield 'Write', exceptions + use(PRESENT, handler.replace('try { (p:UInt64):void }', write)), '59 91', 0
    yield 'Protected', use(BASE, 'try { p; behave @print(73:UInt64) } finally { behave @print(78:UInt64) };'), '73 78 91', 0
    yield 'Finalizer', use(BASE, 'try { behave @print(73:UInt64) } finally { p; behave @print(78:UInt64) };'), '73 78 91', 0
    yield 'Cleanup', use(BASE, 'defer { behave @print(78:UInt64) }; p;'), '91 78', 0

    index = '''using "std:exceptions" IndexOutOfBoundsError
array Cells[UInt64]:UInt64
proc pick() -> UInt64 { behave @print(71:UInt64); return 1:UInt64 }
'''
    access = '''ref rows = make Cells(1:UInt64, 17:UInt64)
    try { rows[pick()]:void }
    catch (err:const IndexOutOfBoundsError) { behave @print(81:UInt64) };'''
    yield 'Bounds', index + use(BASE, access), '71 81 91', 0


if __name__ == '__main__':
    for tool in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        verify_cases(Path(tool).resolve(), cases(), [])
