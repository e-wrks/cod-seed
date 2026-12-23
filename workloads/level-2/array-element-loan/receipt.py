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


def forwarded_rows():
    for width in (32, 64):
        text = regional(FIELD.replace('UInt32', 'UInt64'), width)
        for name, argument in [('Direct', 'rows[1]'), ('Saved', 'row'),
                               ('DirectField', 'rows[1].item'), ('SavedField', 'row.item')]:
            kind, target = ('UInt64', 'x') if name.endswith('Field') else ('Cell', 'x.item')
            act = f"""func act(x:{kind} in O) -> void forall [owner O] {{
    const ref more = make Growth(1048576, 7:UInt8) in O
    assert more[1048575] == 7:UInt8;
    ({target} <- 59:UInt64):void
}}
"""
            body = text[:text.index(LOANS)].replace('proc demo()', act+'proc demo()')
            if name.startswith('Saved'):
                body += '    const ref row = rows[1]\n'
            body += f"""    act({argument})
    behave @print(rows[1].item)
}}
demo();
"""
            yield f'Forward{name}{width}', body, '59', 1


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
                start = lead.replace(LOANS, '    '+binding)
                case = f'''    case opt of {{
        null -> {{ behave @print(91:UInt64) }}
        ref seen:{kind} -> {{ behave @print(seen:UInt64); (seen <- 73:{kind}):void }}
    }}
'''
                trace = '91 59 19 7 41' if name == 'Null' else '59 73 19 7 41'
                yield prefix+name, start+case+tail, trace, int(not seed)
                if kind != 'UInt32':
                    continue
                if name == 'Copy':
                    absent = start.replace('    ptr opt:', '    first = null;\n    ptr opt:')
                    yield prefix+'AbsentCopy', absent+case+tail, '91 59 19 7 41', int(not seed)
                    old = start.replace(GROW, '    first = null;\n'+GROW)
                    yield prefix+'Prior', old+case+tail, trace, int(not seed)
                if name in ('Null', 'Direct'):
                    attempt = '''    try { behave @print(opt:UInt64) }
    catch (err:const NullPointerException) { behave @print(91:UInt64) };
'''
                    received = 'using "std:exceptions" NullPointerException\n'+start+attempt+tail
                    if name == 'Direct':
                        yield prefix+'Read', received, '59 59 19 7 41', int(not seed)
                    else:
                        yield prefix+'NullRead', received, trace, int(not seed)
                if name == 'Null':
                    restored = start.replace(GROW, '    opt = rows[1].item;\n'+GROW)
                    yield prefix+'Restore', restored+case+tail, '59 73 19 7 41', int(not seed)
                if name == 'Direct':
                    other = start.replace(GROW, '    opt = rows[2].item;\n'+GROW)
                    yield prefix+'Rebind', other+case+tail, '41 59 19 7 73', int(not seed)
                    # Move after matching, either in a declined guard or
                    # after the present arm has received the reference.
                    grow = '''func update(rows:Commands in O) -> bool forall [owner O] {
    const ref more = make Growth(1048576, 7:UInt8) in O
    assert more[1048575] == 7:UInt8
    rows[1].item <- 59:UInt32
    return false
}
'''
                    before = start[:start.index(GROW)].replace('proc demo()', grow+'proc demo()')
                    guarded = case.replace('        null ->', '''        ref skipped:UInt32 | update(rows) -> { behave @print(93:UInt64) }
        null ->''')
                    yield prefix+'Guard', before+guarded+tail, trace, int(not seed)
                    later = case.replace('behave @print(seen:', 'assert !update(rows); behave @print(seen:')
                    yield prefix+'After', before+later+tail, trace, int(not seed)


def refusals():
    for name, source, _, _ in optional(False):
        if name.endswith('UInt32Direct'):
            readonly = source.replace('ptr opt:UInt32', 'ptr opt:const UInt32')
            yield name+'Strength', readonly, 'ref seen:'
            yield name+'ReadOnly', readonly.replace('ref seen:UInt32', 'ref seen:const UInt32'), 'seen <-'

            weaker = source.replace(GROW, """    const ref src:const UInt32 = rows[2].item
    opt = src;
"""+GROW)
            yield name+'RebindReadOnly', weaker, 'opt = src'
            if name == 'CUInt32Direct':
                foreign = source.replace('proc demo()', 'region Store {}\nproc demo()').replace(GROW,
                    """    own region r:Store <- make region {}
    ref outside = make UInt32 in r { 41:UInt32 }
    opt = outside;
"""+GROW)
                yield name+'Owner', foreign, 'opt = outside'
                mixed = source.replace(GROW, '    val other <- 51:UInt32\n    opt = other;\n'+GROW)
                yield name+'WordCell', mixed, 'opt = other'


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        driver = Path(path).resolve()
        seed = driver.name == 'cod-seed'
        valid = [*rows(), *forwarded_rows()] if seed else []
        verify_cases(driver, [*valid, *optional(seed)], refusals())
