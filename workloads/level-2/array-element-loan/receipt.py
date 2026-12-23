"""Retain the selected row and field through a move of their actual backing."""
from pathlib import Path
import sys

from check import HERE, verify_cases

FIELD = (HERE / 'SavedField.cod').read_text()
LOANS = '''    ref chosen = rows[1].item
    const ref alias = chosen'''
GROW = '''    const ref more = make Growth(1048576, 7:UInt8)
    assert more[1048575] == 7:UInt8'''


def regional(source, width):
    return source.replace('proc demo()', 'region Store {}\nproc demo()').replace('    ref rows =',
        f'    own region r:Store <- make region({width} -> ptr_bits) {{}}\n    ref rows =').replace(
        'tail <- 19:UInt8 })', 'tail <- 19:UInt8 }) in r').replace('7:UInt8)\n    assert', '7:UInt8) in r\n    assert')


def rows():
    for width in (32, 64):
        for kind in ('UInt64', 'UInt32', 'UInt8'):
            source = regional(FIELD.replace('UInt32', kind), width)
            for name, binding, target in (
                ('Row', 'const ref row = rows[1]', 'row.item'),
                ('Copy', 'const ref row = rows[1]\n    const ref other = row', 'other.item'),
                ('Field', 'const ref field = rows[1].item', 'field'),
                ('FieldCopy', 'const ref field = rows[1].item\n    const ref other = field', 'other'),
                ('ViaRow', 'const ref row = rows[1]\n    const ref field = row.item', 'field'),
            ):
                text = source.replace(LOANS, '    '+binding).replace('alias:UInt64', target+':UInt64')
                text = text.replace('chosen <- 23:', target+' <- 23:')
                yield f'{name}{kind}In{width}', text, '59 7 23 19 41', 1


def optional(seed):
    for layout in ('CoD', 'C'):
        declaration = 'data Cell' if layout == 'CoD' else 'data "C" Cell'
        for kind in ('UInt8', 'UInt32', 'UInt64'):
            prefix = layout + kind
            text = FIELD.replace('data Cell', declaration).replace('UInt32', kind)
            lead, tail = text.split('    behave @print(alias:UInt64)')
            tail = tail[tail.index('    behave @print(rows[1].item'):]
            tail = tail.replace('    behave @print(rows[2].item', '''    behave @print(rows[2].tag:UInt64)
    behave @print(rows[2].item''')
            for name, binding in (
                ('Direct', f'ptr opt:{kind} = rows[1].item'),
                ('Named', f'ref item = rows[1].item\n    ptr opt:{kind} = item'),
                ('Copy', f'ptr first:{kind} = rows[1].item\n    ptr opt:{kind} = first'),
                ('Null', f'ptr opt:{kind} = rows[1].item; (opt = null):void'),
            ):
                start = lead.replace(LOANS,'    '+binding)
                case = f'''    case opt of {{
        null -> {{ behave @print(91:UInt64) }}
        ref seen:{kind} -> {{ behave @print(seen:UInt64); (seen <- 73:{kind}):void }}
    }}
'''
                trace = '91 59 19 7 41' if name == 'Null' else '59 73 19 7 41'
                yield prefix+name, start+case+tail, trace, int(not seed)


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        driver = Path(path).resolve()
        seed = driver.name == 'cod-seed'
        verify_cases(driver, [*(rows() if seed else []), *optional(seed)], [])
