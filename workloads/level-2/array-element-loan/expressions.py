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


def refusals():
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
        verify_cases(tool, [*cases(seed), *control_flow(seed), *rebind_input(seed)], refusals())
