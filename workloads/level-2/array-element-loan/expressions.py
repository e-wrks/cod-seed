"""Field choices and rebind results retain the selection made at receipt."""
from pathlib import Path
import sys

from check import verify_cases
from receipt import FIELD, GROW, LOANS, regional


def sample(layout, kind, expr, flag=True):
    data = 'data "C" Cell' if layout == 'C' else 'data Cell'
    return (FIELD.replace('data Cell', data).replace('make Commands(3,', 'make Commands(6,')
            .replace('proc demo()', 'proc demo(flag:bool)').replace('demo();', 'demo('+str(flag).lower()+');')
            .replace(LOANS, f'''    ref chosen = rows[1].item
    ref spare = rows[2].item
    const ref alias = {expr}
    spare = rows[0].item
    chosen = rows[0].item''')
            .replace('    chosen <- 23:', '    alias <- 23:')
            .replace('    behave @print(rows[2].item', '''    behave @print(rows[2].tag:UInt64)
    behave @print(rows[2].item''').replace('UInt32',kind))


FIRST = '59 7 23 19 7 41'
SECOND = '41 7 59 19 7 23'
COPY = '41 7 59 19 7 41'
CHOICE = 'if (flag) { chosen } else { spare }'


def cases(seed):
    for layout in ('CoD', 'C'):
        for kind in ('UInt8', 'UInt32', 'UInt64'):
            for tag, expr, flag, expected in (
                ('First', CHOICE, True, FIRST),
                ('Second', CHOICE, False, SECOND),
                ('Rebind', 'spare = chosen', True, FIRST),
                ('Grouped', '(spare = chosen)', True, COPY),
            ):
                name = layout+kind+tag
                text = sample(layout, kind, expr, flag)
                yield name, text, expected, int(not seed)
                if seed and layout == 'CoD':
                    for width in (32, 64):
                        yield name+'In'+str(width), regional(text, width), expected, 1


def control_flow(seed):
    traced = """if (test(flag)) {
        behave @print(73:UInt64);
        chosen
    } else {
        behave @print(79:UInt64);
        spare
    }"""
    test = """proc test(flag:bool) -> bool {
    behave @print(71:UInt64)
    return flag
}
"""
    for layout in ('CoD', 'C'):
        for flag in (True, False):
            label = layout+str(flag)
            restricted = (sample(layout, 'UInt8', CHOICE, flag)
                          .replace('ref spare =', 'ref spare:const UInt8 =')
                          .replace('    alias <- 23:UInt8\n', ''))
            yield label+'Restricted', restricted, ('59' if flag else '41')+' 7 59 19 7 41', int(not seed)
            text = sample(layout, 'UInt8', traced, flag).replace('proc demo(', test+'proc demo(')
            yield label+'Trace', text, ('71 73 '+FIRST if flag else '71 79 '+SECOND), int(not seed)
            for left in (True, False):
                branch = 'if (flag) { chosen } else { return }' if left else 'if (flag) { return } else { chosen }'
                text = sample(layout, 'UInt8', branch, flag)
                take = flag == left
                yield label+'Return'+str(left), text, FIRST if take else '', int(take and not seed)
                if seed and layout == 'CoD':
                    yield label+'MoveReturn'+str(left), regional(text, 32), FIRST if take else '', int(take)
        for action, expr in [('Choice', CHOICE), ('Assign', 'spare = chosen')]:
            small = sample(layout, 'UInt8', expr).replace(GROW, GROW.replace('1048576', '2').replace('1048575', '1'))
            yield layout+action+'Small', small, FIRST, 0


def rebind_input(seed):
    pick = """proc pick() -> UInt64 {
    behave @print(67:UInt64)
    return 1:UInt64
}
"""
    for layout in ('CoD', 'C'):
        source = sample(layout, 'UInt8', 'spare = rows[pick()].item').replace('proc demo(', pick+'proc demo(')
        source = source.replace('    spare = rows[0].item', """    spare <- 37:UInt8
    behave @print(rows[1].item:UInt64)
    spare = rows[0].item""")
        yield layout+'Pick', source, '67 37 '+FIRST, int(not seed)
        if seed and layout == 'CoD':
            yield layout+'PickMoved', regional(source, 64), '67 37 '+FIRST, 1
        yield layout+'GroupBranch', sample(layout, 'UInt8', '('+CHOICE+')'), COPY, int(not seed)


def direct_arms(seed):
    for layout in ('CoD', 'C'):
        for tag, yes, no in (
            ('Left', 'rows[1].item', 'spare'),
            ('Right', 'chosen', 'rows[2].item'),
            ('Both', 'rows[1].item', 'rows[2].item'),
        ):
            for flag in (True, False):
                label = layout+tag+str(flag)
                text = sample(layout, 'UInt8', f'if (flag) {{ {yes} }} else {{ {no} }}', flag)
                expected = FIRST if flag else SECOND
                yield label, text, expected, int(not seed)
                if seed and layout == 'CoD':
                    yield label+'Moved', regional(text, 32), expected, 1


def lexical_cell(layout, expr, flag):
    return (sample(layout, 'UInt8', expr, flag)
            .replace('    ref spare = rows[2].item', '    val other <- 31:UInt8\n    ref spare = other')
            .replace('    spare = rows[0].item\n', '')
            .replace('    behave @print(rows[1].tag', '    behave @print(other:UInt64)\n    behave @print(rows[1].tag'))


def mixed_cells(seed):
    for tag, expr, flag, trace in (
        ('WordFirst', CHOICE, True, '59 31 7 23 19 7 41'),
        ('WordSecond', CHOICE, False, '31 23 7 59 19 7 41'),
        ('WordSlot', 'spare = chosen', True, '59 31 7 23 19 7 41'),
        ('WordInput', 'chosen = spare', True, '31 23 7 59 19 7 41'),
    ):
        yield tag, lexical_cell('CoD', expr, flag), trace, int(not seed)


def refusals():
    for tag, expr in [('Choice', CHOICE), ('Slot', 'spare = chosen'), ('Input', 'chosen = spare')]:
        yield 'Packed'+tag, lexical_cell('C', expr, True), 'ref alias ='
        foreign = (sample('C', 'UInt32', expr)
                   .replace('proc demo(', 'region Storage {}\nproc demo(')
                   .replace('    ref spare = rows[2].item',
                            '    own region r:Storage <- make region {}\n    ref spare = make UInt32 in r { 31:UInt32 }')
                   .replace('    spare = rows[0].item\n', ''))
        yield 'Foreign'+tag, foreign, 'ref alias ='

    for layout in ('C', 'CoD'):
        text = sample(layout, 'UInt8', CHOICE)
        for target in ('chosen', 'spare'):
            restricted = text.replace(f'ref {target} =', f'ref {target}:const UInt8 =').replace(
                f'    {target} = rows[0].item\n', '')
            yield layout+target+'ReadOnly', restricted, 'alias <- 23'
            yield layout+target+'Strength', restricted.replace('ref alias =', 'ref alias:UInt8 ='), 'ref alias:'
        rebind = sample(layout, 'UInt8', 'spare = chosen').replace('ref chosen =', 'ref chosen:const UInt8 =')
        yield layout+'RebindReadOnly', rebind, 'spare = chosen'


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        tool = Path(path).resolve()
        seed = tool.name == 'cod-seed'
        valid = [*cases(seed), *control_flow(seed), *rebind_input(seed)]
        valid.extend(mixed_cells(seed))
        valid.extend(direct_arms(seed))
        verify_cases(tool, valid, refusals())
