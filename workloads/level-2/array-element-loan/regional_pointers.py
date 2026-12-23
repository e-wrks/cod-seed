"""A nullable regional slot keeps its target contract through absence."""
from pathlib import Path
import sys

from check import verify_cases
from regional_fields import READ, direct, optional, record, regional

ABSENT = '91 7 59 19 41'
VIEW = '59 7 59 19 41'


def field_source(kind, width, native):
    text = regional(direct('ref field = rows[1].item'), width).replace('UInt32', kind)
    return text.replace('data Cell', 'data "C" Cell') if native else text


def readonly(source, kind, role, writable=False):
    slot = f'''const ref other:const Commands = rows
    ptr opt:const {kind}{role} = other[1].item'''
    text = optional(source, kind, slot).replace(
        f'ref seen:{kind} in r', f'ref seen:const {kind}{role}')
    return text if writable else text.replace(f'; (seen <- 23:{kind}):void', '')


def clients(kind, width, native):
    base = field_source(kind, width, native)
    slot = f'ptr opt:{kind} in r = '
    start = slot+'rows[2].item;'
    empty = slot+'null;'
    clear = ' (opt = null):void;'
    select = ' (opt = rows[1].item):void'
    other = f'ptr other:{kind} in r = '
    named = other+'rows[1].item;'
    copy = ' (opt = other):void;'
    reset = ' (other = null):void'
    for tag, init, expected in [
        ('Direct', start+select, READ),
        ('Cleared', start+clear+select, READ),
        ('Empty', empty+select, READ),
        ('StillEmpty', empty+clear, ABSENT),
        ('NamedRef', start+clear+' const ref other = rows[1].item;'+copy, READ),
        ('NamedPtr', start+clear+' '+named+copy+reset, READ),
        ('EmptyDest', empty+' '+named+copy+reset, READ),
        ('EmptySource', start+' '+other+'null;'+copy, ABSENT),
        ('FilledSource', start+' '+other+'null; (other = rows[1].item):void;'+copy+reset, READ),
        ('InferredDest', start.replace(' in r', '')+' '+named+copy+reset, READ),
        ('InferredSource', start+' '+named.replace(' in r', '')+copy+reset, READ),
        ('Saved', other+'null; '+slot+'other = rows[1].item;'+reset, READ),
        ('SavedNull', named+' '+slot+'other = null;', ABSENT),
        ('Copy', named+' '+slot+'other;'+reset, READ),
    ]:
        yield tag, optional(base, kind, init), expected, 1
    for tag, role in [('Read', ''), ('Explicit', ' in r')]:
        yield tag, readonly(base, kind, role), VIEW, 1
    if kind == 'UInt32':
        read = readonly(base, kind, ' in r')
        yield 'ViewReset', read.replace('= other[1].item',
            '= null; (opt = other[1].item):void'), VIEW, 1
        yield 'Small', optional(base, kind, start+clear+select).replace(
            '1048576', '2').replace('1048575', '1'), READ, 0
        if not native:
            yield 'Record', record(optional(base, kind, empty+select)), '59 7 23 19', 1


def forwarded(kind, width, native):
    show = f"""proc show(ptr p:const {kind} in O) -> void forall [const owner O] {{
    case p of {{
        null -> {{ behave @print(91:UInt64) }}
        ref seen:const {kind} in O -> {{ behave @print(seen:UInt64) }}
    }}
}}
proc relay(ptr p:const {kind} in O) -> void forall [const owner O] {{ show(p) }}
"""
    source = field_source(kind, width, native).replace('proc demo()', show+'proc demo()')
    before = source[:source.index('    ref field =')]
    grow = source[source.index('    const ref more'):source.index('    behave @print(field:')]
    slot = f'ptr opt:{kind} in r = '
    for name, init, trace in [
        ('Present', slot+'rows[1].item', '59'),
        ('Cleared', slot+'rows[1].item; (opt = null):void', '91'),
        ('Empty', slot+'null', '91'),
        ('Filled', slot+'null; (opt = rows[1].item):void', '59')
    ]:
        setup = before+'    '+init+'\n'
        yield 'Pass'+name, setup+grow+'    show(opt)\n}\ndemo();\n', trace, 1
        yield 'Relay'+name, setup+grow+'    relay(opt)\n}\ndemo();\n', trace, 1
        changed = '    (opt = null):void' if trace == '59' else '    (opt = rows[1].item):void'
        yield 'Defer'+name, setup+'    defer show(opt);\n'+changed+'\n'+grow+'}\ndemo();\n', trace, 1


def cases():
    for width in (32, 64):
        for native in (False, True):
            for kind in ('UInt8', 'UInt32', 'UInt64'):
                prefix = ('C' if native else 'CoD') + kind + 'In' + str(width)
                for tag, text, trace, moves in clients(kind, width, native):
                    yield prefix+tag, text, trace, moves
                if kind != 'UInt64':
                    for tag, text, trace, moves in forwarded(kind, width, native):
                        yield prefix+tag, text, trace, moves


def refusals():
    for native, prefix in [(False, 'CoD'), (True, 'C')]:
        base = field_source('UInt32', 32, native)
        for tag, role in [('ReadOnly', ''), ('OwnerReadOnly', ' in r')]:
            yield prefix+tag, readonly(base, 'UInt32', role, True), 'seen <-'
        view = readonly(base, 'UInt32', ' in r')
        yield prefix+'Strength', view.replace('opt:const', 'opt:'), 'ptr opt'
        start = 'ptr opt:UInt32 in r = null;\n    '
        for tag, init, expr in [
            ('Grouped', '', '(rows[1].item)'),
            ('Bits', '', '42:UInt32'),
            ('WrongType', '', 'rows[1].tail'),
            ('ViewReadOnly', 'const ref other:const Commands = rows', 'other[1].item'),
            ('NullReadOnly', 'ptr other:const UInt32 in r = null', 'other'),
            ('Foreign', 'own region s:Store <- make region {}\n    ptr other:UInt32 in s = null', 'other'),
        ]:
            slot = start+(init+';\n    ' if init else '')+'(opt = '+expr+'):void'
            yield prefix+tag, optional(base, 'UInt32', slot), '(opt ='


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        verify_cases(Path(path).resolve(), cases(), refusals())
