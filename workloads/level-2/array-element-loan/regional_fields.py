"""A regional field keeps the same layout across saved and live selections."""
from pathlib import Path
import sys

from check import HERE, verify_cases
from receipt import FIELD, LOANS, regional

LIVE = (HERE / 'RegionalField.cod').read_text()
READ = '59 7 23 19 41'
REBOUND = '59 73 23 19 7 29 19 53'


def direct(slot):
    return FIELD.replace(LOANS, '    '+slot).replace('alias:UInt64', 'field:UInt64').replace(
        'chosen <- 23:', 'field <- 23:')


def record(text):
    return text.replace('ref rows = make Commands(3, make Cell {', 'ref row = make Cell in r {').replace(
        '19:UInt8 }) in r', '19:UInt8 }').replace('rows[1]', 'row').replace(
        '    behave @print(rows[2].item:UInt64)\n', '')


def coordinate(text):
    pick = """proc pick(a:Commands in O) -> UInt64 forall [owner O] {
    behave @print(71:UInt64)
    const ref more = make Growth(1048576, 7:UInt8) in O
    assert more[1048575] == 7:UInt8
    assert a[0].item == 53:UInt32
    return 0:UInt64
}
"""
    head = text[:text.index('    ref field =')]
    tail = text[text.index('    rows[1].item <- 59'):].replace('rows[', 'old[')
    return head.replace('proc demo()', pick+'proc demo()')+"""    const ref old = rows
    const ref other = make Commands(1, make Cell { tag <- 2:UInt8; item <- 53:UInt32; tail <- 3:UInt8 }) in r
    ref field = rows[(rows = other).size + pick(rows)].item
"""+tail.replace('}\ndemo();', '    behave @print(rows[0].item:UInt64)\n}\ndemo();')


def optional(text, kind, slot):
    return text.replace('ref field = rows[1].item', slot).replace(
        f'    behave @print(field:UInt64)\n    field <- 23:{kind}', f'''    case opt of {{
        null -> {{ behave @print(91:UInt64) }}
        ref seen:{kind} in r -> {{ behave @print(seen:UInt64); (seen <- 23:{kind}):void }}
    }}''')


def choices(source):
    # A named sibling must preserve the same layout as a direct field.
    for form, expr in [
        ('If', 'if (flag) { rows[1].item } else { before }'),
        ('Case', 'case flag of { true -> { rows[1].item }; false -> { before } }'),
    ]:
        for flag, trace in [('true', READ), ('false', '41 7 59 19 23')]:
            text = source.replace('proc demo()', 'proc demo(flag:bool)').replace('demo();', f'demo({flag});')
            yield form+flag.title(), text.replace('ref field = rows[1].item',
                'const ref before = rows[2].item\n    ref field = '+expr), trace, 1


def readonly_fields(source):
    view = 'const ref viewRows:const Commands = rows\n    '
    for name, expr in [('If', 'if (true) { viewRows[1].item } else { viewRows[2].item }'),
                       ('Case', 'case true of { true -> { viewRows[1].item }; false -> { viewRows[2].item } }')]:
        text = source.replace('ref field = rows[1].item', view+'ref field = '+expr)
        yield name, text, expr


def protected_fields(source):
    field = 'rows[1].item'
    receipt = 'ref field = '
    original = receipt + field
    selected = 'try { '+field+' } finally { behave @print(83:UInt64) }'
    trace = '83 '+READ
    yield 'Try', source.replace(original, receipt+selected), trace, 1
    readonly = source.replace(original, 'const ref viewRows:const Commands = rows\n    '+
        receipt+selected.replace(field, 'viewRows[1].item'))
    yield 'TryView', readonly.replace('    field <- 23:UInt32\n', ''), '83 59 7 59 19 41', 1
    yield 'TryValue', source.replace(original, receipt+selected.replace(field, '41:UInt32')), '83 41 7 59 19 41', 1
    yield 'TryNamed', source.replace(original,
        'const ref before = '+field+'\n    '+receipt+selected.replace(field, 'before')), trace, 1
    yield 'TryTyped', source.replace(original, 'ref field:UInt32 in r = '+selected), trace, 1
    yield 'TryAssign', source.replace(original, 'ref field = rows[2].item\n    field = '+selected), trace, 1
    yield 'TryGrouped', source.replace(original, receipt+'('+selected+')'), '83 41 7 59 19 41', 1
    caught = selected.replace('try', 'try { rows[3].item } catch (e:const IndexOutOfBoundsError)')
    yield 'Catch', 'using "std:exceptions" IndexOutOfBoundsError\n'+source.replace(
        original, receipt+caught), trace, 1


def cases(seed=True):
    for width in (32, 64):
        base = regional(direct('ref field = rows[1].item'), width)
        for layout in ('CoD', 'C'):
            for kind in ('UInt8', 'UInt32', 'UInt64'):
                def adapt(text):
                    return text.replace('data Cell', 'data "C" Cell' if layout == 'C' else 'data Cell').replace(
                        'UInt32', kind)
                client = adapt(base)
                live = adapt(LIVE.replace('32 -> ptr_bits', f'{width} -> ptr_bits'))
                fixed = client.replace('ref field =', 'const ref field =')
                prefix = layout+kind+'In'+str(width)
                for tag, text, trace in [('Field', client, READ), ('Fixed', fixed, READ),
                                         ('Saved', live, REBOUND)]:
                    yield prefix+tag, text, trace, 1
                    if tag in ('Saved', 'Field'):
                        yield prefix+tag+'Small', text.replace('1048576', '2').replace('1048575', '1'), trace, 0
                # Standalone regional C construction stops before field receipt on the booter.
                if seed or layout == 'CoD':
                    yield prefix+'Record', record(client), '59 7 23 19', 1
                    yield prefix+'RecordFixed', record(fixed), '59 7 23 19', 1
                if kind == 'UInt32':
                    for tag, text, trace, moves in (*choices(client), *protected_fields(client)):
                        yield prefix+tag, text, trace, moves
                    for tag, text, expr in readonly_fields(client):
                        read = text.replace('    field <- 23:UInt32\n', '')
                        yield prefix+tag+'View', read, '59 7 59 19 41', 1
                        yield prefix+tag+'Value', read.replace('ref field =', 'val field <-'), '41 7 59 19 41', 1
                        yield prefix+tag+'Grouped', read.replace(expr, '('+expr+')'), '41 7 59 19 41', 1
                    if layout == 'CoD':
                        yield prefix+'ViaRow', client.replace('ref field = rows[1].item',
                            'const ref row = rows[1]\n    ref field = row.item'), READ, 1
                    yield prefix+'Coordinate', adapt(coordinate(base)), '71 '+READ+' 53', 1
                    yield prefix+'Grouped', client.replace('field = rows[1].item', 'field = (rows[1].item)'), '41 7 59 19 41', 1
                    yield prefix+'Copy', client.replace('ref field = rows[1].item',
                        'const ref prior = rows[1].item\n    ref field = prior'), READ, 1
                    yield prefix+'Result', live.replace('const ref prior = field\n    field = rows[2].item',
                        'ref temp = rows[2].item\n    const ref prior = temp = field\n    field = rows[2].item'), REBOUND, 1
                ptr = f'ptr opt:{kind} in r = rows[1].item'
                yield prefix+'Present', optional(client, kind, ptr), READ, 1
                yield prefix+'Null', optional(client, kind, ptr+'; (opt = null):void'), '91 7 59 19 41', 1


def refusals():
    base = regional(direct('ref field = rows[1].item'), 32)
    scoped = 'try { case 41:UInt32 of { val n:UInt32 -> { n } } } finally { behave @print(83:UInt64) }'
    yield 'TryLifetime', base.replace('field = rows[1].item', 'field = '+scoped), 'ref field ='
    mixed = 'try { rows[1].item } catch (e:const IndexOutOfBoundsError) { 41:UInt32 }'
    yield 'TryMixed', 'using "std:exceptions" IndexOutOfBoundsError\n'+base.replace(
        'field = rows[1].item', 'field = '+mixed), 'ref field ='

    for layout in ('CoD', 'C'):
        source = LIVE if layout == 'CoD' else LIVE.replace('data Cell', 'data "C" Cell')
        client = base if layout == 'CoD' else base.replace('data Cell', 'data "C" Cell')
        for tag, text, _ in readonly_fields(client):
            yield layout+tag+'ReadOnly', text, 'field <- 23:UInt32'
        yield layout+'FixedSlot', source.replace('ref field =', 'const ref field ='), 'field = rows[2]'
        readonly = source.replace('ref field =', 'ref field:const UInt32 in r =')
        yield layout+'SavedReadOnly', readonly, 'prior <-'
        view = source.replace('const ref old = rows', 'const ref viewRows:const Commands = rows\n    const ref old = rows')
        view = view.replace('ref field = rows[1]', 'ref field = viewRows[1]')
        yield layout+'ViewReadOnly', view, 'prior <-'
        yield layout+'Strength', view.replace('ref field =', 'ref field:UInt32 in r ='), 'ref field:'
        foreign = source.replace('    field = rows[2].item', '''    own region s:Store <- make region {}
    ref other = make Commands(3, make Cell { tag <- 2:UInt8; item <- 53:UInt32; tail <- 3:UInt8 }) in s
    field = other[2].item''')
        yield layout+'DifferentOwner', foreign, 'field = other'
        yield layout+'TryReadOnly', view.replace('field = viewRows[1].item',
            'field = try { viewRows[1].item } finally { behave @print(83:UInt64) }'), 'prior <-'
        yield layout+'TryOwner', foreign.replace('field = other[2].item',
            'field = try { other[2].item } finally { behave @print(83:UInt64) }'), 'field = try'


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        driver = Path(path).resolve()
        seed = driver.name == 'cod-seed'
        verify_cases(driver, cases(seed), refusals())
