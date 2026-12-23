"""Saved CoD rows and their fields, including fields of C-layout rows."""
from pathlib import Path
import sys

from check import HERE, verify_cases

FIELD = (HERE / 'SavedField.cod').read_text()
READONLY = (HERE / 'ReadonlyField.cod').read_text()
DESTINATION = (HERE / 'SavedDestination.cod').read_text()


def through_row(text):
    return text.replace('    const ref chosen = viewRows[1].value',
                        '    const ref picked = viewRows[1]\n    const ref chosen = picked.value')


def growing_input(source, kind):
    helper = DESTINATION[DESTINATION.index('func grow'):DESTINATION.index('proc demo')]
    source = source[:source.index('    const ref more')] + source[source.index('    rows[1].item'):]
    return source.replace('proc demo()', helper+'proc demo()').replace(
        '    ref rows', '    val n <- 23:UInt64\n    const ref live = n\n    ref rows').replace(
        f'chosen <- 23:{kind}', f'chosen <- grow(n):{kind}')


def retained_result(source, kind, destination):
    return source.replace(f'chosen <- 23:{kind}', 'behave @print(result:UInt64)').replace(
        'const ref alias = chosen', f'''const ref result = {destination} <- 23:{kind}
    const ref alias = result
    behave @print(result:UInt64)''')


def replace_array(source, kind):
    select, rest = source.split('    const ref more')
    replacement = f'''    const ref original = rows
    const ref next = make Commands(1, make Cell {{ tag <- 9:UInt8; item <- 53:{kind}; tail <- 11:UInt8 }})
    rows = next
'''
    return select + replacement + '    const ref more' + rest.replace('rows[', 'original[').replace(
        '}\ndemo();', '    behave @print(rows[0].item:UInt64)\n}\ndemo();')


def transfers(layout, declaration, seed):
    source = DESTINATION.replace('data Cell', declaration)
    moves = int(not seed)
    operation = 'chosen <- (chosen = spare) + grow(n)'
    yield layout+'Selected', source, '17 17 23', moves
    if not seed:
        yield layout+'Augmented', source.replace('chosen <-', 'chosen <-:+'), '17 17 64', moves
    failing = 'using "std:exceptions" IndexOutOfBoundsError\n' + source.replace(
        'return n', 'return more[1048576]:UInt64').replace(
        operation, 'try { ('+operation+'):void } catch (error:const IndexOutOfBoundsError) { behave @print(91:UInt64) };')
    yield layout+'Failure', failing, '91 17 17 41', moves
    for tag, rhs, expected in [('Result', operation, '23 89'), ('Snapshot', '('+operation+')', '23 23')]:
        text = source.replace(operation, 'const ref result = '+rhs).replace(
            '    behave @print(chosen)', '''    behave @print(result)
    rows[1].value <- 89:UInt64
    behave @print(result)
    behave @print(chosen)''')
        yield layout+tag, text, expected+' 17 17 89', moves
        # Keep the first growth small. The only move now occurs after
        # the result has been saved, before the update to the original row.
        later = text.replace('1048576', '2').replace('1048575', '1').replace(
            '    rows[1].value <- 89:UInt64', '''    const ref mirror = result
    const ref large = make Growth(4194304, 7:UInt8)
    assert large[4194303] == 7:UInt8
    rows[1].value <- 89:UInt64
    behave @print(mirror)''')
        yield layout+tag+'Later', later, expected+' '+expected.split()[1]+' 17 17 89', moves


def forwarded(source, kind, mode, argument):
    if mode == 'Value':
        act = f'func act(x:{kind}) -> UInt64 {{ return x:UInt64 }}'
    elif mode == 'Read':
        act = f'func act(x:const {kind} in O) -> UInt64 forall [const owner O] {{ return x:UInt64 }}'
    elif mode == 'Defer':
        act = f'proc act(x:{kind} in O) -> void forall [owner O] {{ x <- 73:{kind} }}'
    else:
        act = f'func act(x:{kind} in O) -> UInt64 forall [owner O] {{ x <- 73:{kind}; return x:UInt64 }}'
    body = source[:source.index('    behave @print(alias')]
    if argument == 'result':
        body += f'    const ref result = chosen <- 23:{kind}\n'
    call = f'defer act({argument});' if mode == 'Defer' else f'behave @print(act({argument}))'
    return body.replace('proc demo', act+'\nproc demo') + f"""    {call}
    behave @print(rows[1].item:UInt64)
    behave @print(rows[1].tail:UInt64)
    behave @print(rows[2].tag:UInt64)
    behave @print(rows[2].item:UInt64)
}}
demo();
"""


def variants(seed):
    for layout in ('CoD', 'C'):
        declaration = 'data Cell' if layout == 'CoD' else 'data "C" Cell'
        for kind in ('UInt8', 'UInt32', 'UInt64'):
            name = layout + kind
            source = FIELD.replace('data Cell', declaration).replace('UInt32', kind)
            yield name+'Value', forwarded(source, kind, 'Value', 'alias'), '59 59 19 7 41', int(not seed)
            if seed or layout == 'CoD' or kind == 'UInt64':
                yield name+'Write', forwarded(source, kind, 'Write', 'chosen'), '73 73 19 7 41', int(not seed)
                yield name+'Read', forwarded(source, kind, 'Read', 'alias'), '59 59 19 7 41', int(not seed)
            sibling = source.replace('    ref rows =', '    val n <- 0\n    const ref live = n\n    ref rows =')
            for tag, text in [(name, source), (name+'Sibling', sibling)]:
                yield tag, text, '59 7 23 19 41', int(not seed)
            yield name+'Input', growing_input(source, kind), '59 7 23 19 41', int(not seed)
            replaced = replace_array(source, kind)
            yield name+'Replaced', replaced, '59 7 23 19 41 53', int(not seed)
            if layout == 'CoD':
                via = replaced.replace('ref chosen = rows[1].item',
                                       'const ref held = rows[1]\n    ref chosen = held.item')
                yield name+'ViaRow', via, '59 7 23 19 41 53', int(not seed)
                whole = replaced.replace('ref chosen = rows[1].item\n    const ref alias = chosen',
                                         'const ref held = rows[1]').replace(
                    'alias:UInt64', 'held.item:UInt64').replace('chosen <- 23', 'held.item <- 23')
                yield name+'HeldRow', whole, '59 7 23 19 41 53', int(not seed)
            for tag, place in [('Named', 'chosen'), ('Direct', 'rows[1].item')]:
                yield name+tag, retained_result(source, kind, place), '23 59 59 7 59 19 41', int(not seed)
            if kind == 'UInt64' and (layout == 'CoD' or seed):
                row = sibling.replace('ref chosen = rows[1].item\n    const ref alias = chosen',
                                      'const ref chosen = rows[1]')
                row = row[:row.index('    rows[1].item <-')] + '''    behave @print(chosen.item)
    rows[1].item <- 59:UInt64
    behave @print(chosen.item)
}
demo();
'''
                yield name+'Row', row, '41 59', int(not seed)
        view = READONLY.replace('data Cell', declaration)
        yield layout+'Readonly', view, '59 59', 0
        yield layout+'Grouped', view.replace('= viewRows[1].value', '= (viewRows[1].value)'), '41 59', 0
        yield layout+'Value', view.replace('const ref chosen =', 'val chosen <-'), '41 59', 0
        if layout == 'CoD':
            yield 'FromSavedRow', through_row(view), '59 59', 0
        yield from transfers(layout, declaration, seed)


def refusals():
    for kind in ('UInt8', 'UInt32'):
        source = FIELD.replace('data Cell', 'data "C" Cell').replace('UInt32', kind)
        for mode, actual in [('Write', 'chosen'), ('Write', 'alias'), ('Read', 'alias'), ('Read', 'result')]:
            yield 'Packed'+kind+mode+actual, forwarded(source, kind, mode, actual), 'print(act('
        yield 'Packed'+kind+'Defer', forwarded(source, kind, 'Defer', 'chosen'), 'defer act('
    for name, source in [('CoD', READONLY), ('C', READONLY.replace('data Cell', 'data "C" Cell')),
                         ('Saved', through_row(READONLY))]:
        yield name+'ReadOnly', source.replace('rows[1].value <- 59', 'chosen <- 59'), 'chosen <- 59'
        yield name+'Strength', source.replace('ref chosen =', 'ref chosen:UInt64 ='), 'ref chosen:'
    result = DESTINATION.replace('    chosen <-', '    const ref result = chosen <-')
    yield 'ResultReadOnly', result.replace('behave @print(chosen)', 'result <- 89:UInt64'), 'result <-'


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        driver = Path(path).resolve()
        verify_cases(driver, variants(driver.name == 'cod-seed'), refusals())
