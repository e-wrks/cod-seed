"""A borrowed case result keeps the reached field, including its physical layout."""
from pathlib import Path
import sys

from check import coordinates, verify_cases
from expressions import CHOICE, COPY, FIRST, SECOND, sample, refusals
from receipt import FIELD, GROW, regional

SELECT = 'case flag of { true -> { chosen }; false -> { spare } }'
SMALL = GROW.replace('1048576', '2').replace('1048575', '1')


def neighbors(seed):
    direct = (FIELD.replace('data Cell', 'data "C" Cell').replace('UInt32', 'UInt8')
              .replace('make Commands(3,', 'make Commands(8,').replace('    chosen <- 23:', '    alias <- 23:')
              .replace('    behave @print(rows[2].item', '''    behave @print(rows[2].tag:UInt64)
    behave @print(rows[2].item'''))
    joined = (direct.replace('    behave @print(alias:', '    behave @print(other:').replace('    alias <-', '    other <-')
              .replace(GROW, '    const ref other = case true of { true -> { alias }; false -> { chosen } }\n'+GROW))
    for label, text in [('Direct', direct), ('Case', joined)]:
        yield label, text, FIRST, int(not seed)
        yield label+'Small', text.replace(GROW, SMALL), FIRST, 0
    copied = joined.replace('const ref other =', 'const ref selected =').replace(GROW, '    const ref other = selected\n'+GROW)
    yield 'Copy', copied, FIRST, int(not seed)
    present = copied.replace('const ref other = selected', 'ptr opt:UInt8 = selected').replace(
        '    behave @print(other:UInt64)\n    other <- 23:UInt8', '''    case opt of {
        null -> { behave @print(91:UInt64) }
        ref other:UInt8 -> { behave @print(other:UInt64); (other <- 23:UInt8):void }
    }''')
    yield 'Present', present, FIRST, int(not seed)
    boolean = (joined.replace('item:UInt8', 'item:bool').replace('41:UInt8', 'false')
               .replace('59:UInt8', 'true').replace('23:UInt8', 'false'))
    for value in ('other', 'rows[1].item', 'rows[2].item'):
        boolean = boolean.replace('('+value+':UInt64)', '(if ('+value+') { 1:UInt64 } else { 0:UInt64 })')
    yield 'Bool', boolean, '1 7 0 19 7 0', int(not seed)


def arms(seed):
    for layout in ('CoD', 'C'):
        for flag in (True, False):
            prefix = layout+str(flag)
            trace = FIRST if flag else SECOND
            for tag, expr in [('Names', SELECT), ('Left', SELECT.replace('chosen', 'rows[1].item')),
                              ('Right', SELECT.replace('spare', 'rows[2].item')),
                              ('Both', SELECT.replace('chosen', 'rows[1].item').replace('spare', 'rows[2].item'))]:
                text = sample(layout, 'UInt8', expr, flag)
                yield prefix+tag, text, trace, int(not seed)
                if seed and layout == 'CoD':
                    yield prefix+tag+'Moved', regional(text, 32), trace, 1
            for kind in ('UInt32', 'UInt64'):
                text = sample(layout, kind, SELECT, flag)
                yield prefix+kind, text, trace, int(not seed)
                if seed and layout == 'CoD':
                    for width in (32, 64):
                        yield prefix+kind+str(width), regional(text, width), trace, 1
            yield prefix+'Group', sample(layout, 'UInt8', '('+SELECT+')', flag), COPY, int(not seed)
            restricted = (sample(layout, 'UInt8', SELECT, flag).replace('ref spare =', 'ref spare:const UInt8 =')
                          .replace('    alias <- 23:UInt8\n', ''))
            yield prefix+'Restricted', restricted, ('59' if flag else '41')+' 7 59 19 7 41', int(not seed)
            for omitted in ('chosen', 'spare'):
                text = sample(layout, 'UInt8', SELECT.replace(omitted, 'return'), flag)
                take = (omitted == 'spare') == flag
                yield prefix+'Return'+omitted, text, trace if take else '', int(take and not seed)


def exits(seed):
    subject = """proc test(flag:bool) -> bool {
    behave @print(71:UInt64)
    return flag
}
proc pick(i:UInt64) -> UInt64 {
    behave @print(i)
    return i
}
"""
    expr = """case test(flag) of {
        true | test(false) -> { rows[pick(7)].item }
        true -> { behave @print(73:UInt64); rows[pick(1)].item }
        false -> { behave @print(79:UInt64); rows[pick(2)].item }
    }"""
    for flag in (True, False):
        text = sample('C', 'UInt8', expr, flag).replace('proc demo(', subject+'proc demo(')
        yield 'Trace'+str(flag), text, '71 71 73 1 '+FIRST if flag else '71 79 2 '+SECOND, int(not seed)
    resume = 'case flag of { true -> { behave @print(82:UInt64); fallthrough }; () -> { spare } }'
    yield 'Resume', sample('C', 'UInt8', resume), '82 '+SECOND, int(not seed)
    if seed:
        return
    for tag, body in [('Early', 'break chosen'), ('Field', 'break rows[1].item'),
                      ('Nested', 'if (true) { break chosen }; spare'),
                      ('Cleanup', 'try { break chosen } finally { (chosen = spare):void; behave @print(83:UInt64) }')]:
        text = sample('C', 'UInt8', SELECT.replace('chosen', body))
        yield tag, text, ('83 ' if tag == 'Cleanup' else '')+FIRST, 1
    both = SELECT.replace('chosen', 'break chosen').replace('spare', 'break spare')
    yield 'BothBreak', sample('C', 'UInt8', both, False), SECOND, 1
    interrupted = 'try { break chosen } finally { return }'
    yield 'CleanupReturn', sample('C', 'UInt8', SELECT.replace('chosen', interrupted)), '', 0
    # Move the backing between selection and delivery of the break.
    grow = '''proc grow(anchor:UInt64 in O) -> void forall [owner O] {
    const ref more = make Growth(1048576, 7:UInt8) in O
    assert more[1048575] == 7:UInt8
}
'''
    moved = 'try { break chosen } finally { grow(n); (chosen = spare):void; behave @print(83:UInt64) }'
    text = sample('C', 'UInt8', SELECT.replace('chosen', moved)).replace(GROW, '')
    text = text.replace('proc demo(', grow+'proc demo(').replace('    ref rows =', '    val n <- 17:UInt64\n    ref rows =')
    yield 'CleanupMoved', text, '83 '+FIRST, 1


def moved_coordinate():
    # The coordinate sees the new array. The field still belongs to
    # the original array, selected before evaluating the coordinate.
    for name, text, trace, moves in coordinates(True):
        if name not in ('PickOriginal32', 'PickOriginal64'):
            continue
        text = (text.replace('array Counts[UInt32]:UInt64', 'data Cell { tag:UInt8, item:UInt64, tail:UInt8 }\n'
                             'array Counts[UInt32]:Cell')
                .replace('a[0]', 'a[0].item').replace('original[1]', 'original[1].item')
                .replace('ref cell = a[(a = spare).size + pick(a)]',
                         'const ref cell = case true of { true -> { a[(a = spare).size + pick(a)].item }; '
                         'false -> { a[0].item } }'))
        for n in (17, 53):
            text = text.replace(f'{n}:UInt64) in r', f'make Cell {{ tag <- 7:UInt8; item <- {n}:UInt64; tail <- 19:UInt8 }}) in r')
        yield name, text, trace, moves
        if name == 'PickOriginal64':
            return


def rejected():
    for tag, text, site in refusals():
        if CHOICE in text:
            yield tag, text.replace(CHOICE, SELECT), site


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        driver = Path(path).resolve()
        seed = driver.name == 'cod-seed'
        valid = [*neighbors(seed), *arms(seed), *exits(seed)]
        if seed:
            valid.extend(moved_coordinate())
        verify_cases(driver, valid, rejected())
