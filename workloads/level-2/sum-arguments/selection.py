"""Check a saved array selection independently of the current field or slot."""
from pathlib import Path
import re
from subprocess import run
import sys

from check import CLANG, verify
from indexed import START, field_inputs


def copies(source, receiver, count):
    bindings = ''
    for name in ('first', 'second')[:count]:
        bindings += f'    const ref {name} = {receiver}\n'
        receiver = name
    return source.replace('    behave @print(read(table.rows[', bindings + f'    behave @print(read({receiver}[')


def clients():
    for name, files, source, _ in field_inputs():
        if not name.startswith('field-') or not name.endswith('-write'):
            continue
        _, kind, width, _ = name.split('-')
        label = f'{kind}-{width}'
        empty = 'make Row { n <- 0:UInt64 }' if kind == 'product' else 'make Absent'
        begin = '    behave @print(read(table.rows['
        saved = source.replace(begin, '    const ref arguments = table.rows\n' + begin)
        for route, text, receiver in [('saved', saved, 'arguments'), ('ordinary', source, 'rows'), ('alias', source, 'rows')]:
            if route != 'saved':
                formal = 'ref var rows' if route == 'alias' else 'rows'
                text = text.replace('test(table:Table', f'test({formal}:Rows').replace('test(table)', 'test(rows)')
                text = text.replace('        table.rows[', '        rows[')
            if route == 'alias':
                # No other input supplies the actual placement. Rebind during
                # the coordinate, then read the caller's slot after the call.
                spare = f'    ref spare = make Rows(2:UInt64, {empty}) in A\n'
                live = copies(text, receiver, 0).replace(START, spare + START)
                live = live.replace('rows[coord()]', 'rows[{ rows = spare; coord() }]')
                live = live.replace('    test(rows)', '    test(rows)\n    behave @print(read(rows[1:UInt64], 0:UInt64))')
                yield f'live-{label}', files, live, '71 73 41 59'
            for count in range(3):
                yield f'{route}-{label}-{count}', files, copies(text, receiver, count), '71 73 59'

        # Keep a second path to the old array so both targets can be changed.
        for direct in (False, True):
            variant = 'direct' if direct else 'kept'
            text = copies(saved, 'arguments', 2)
            if direct:
                text = text.replace('read(second[', 'read(table.rows[')
            text = text.replace('test(table:Table in A)', 'test(table:Table in A, prior:Rows in A)')
            text = text.replace('test(table)', 'test(table, rows)')
            fill = next(line for line in text.splitlines() if 'table.rows[1:UInt64] <-' in line)
            old = fill.replace('table.rows', 'prior').replace('59:UInt64', '67:UInt64')
            replace = f'    ref spare = make Rows(2:UInt64, {empty}) in A\n    table.rows = spare\n'
            update = text.replace(START, replace + START).replace(fill, fill + '\n' + old)
            update = update.replace('    }))', '    }))\n    behave @print(read(table.rows[1:UInt64], 0:UInt64))')
            result = '71 73 59 59' if direct else '71 73 67 59'
            yield f'{variant}-{label}-replace', files, update, result
            slot = update.replace('test(table:Table', 'test(ref var rows:Rows').replace('test(table, rows)', 'test(rows, rows)')
            slot = slot.replace('table.rows', 'rows')
            yield f'{variant}-{label}-slot', files, slot, result
            grow = update[update.index('        const ref more'):update.index(fill)]
            early = update.replace(grow, '').replace(START, grow + START, 1)
            yield f'{variant}-{label}-early', files, early, result

            short = 'using "std:exceptions" IndexOutOfBoundsError\n' + text
            short = short.replace(START, replace.replace('Rows(2:', 'Rows(1:') + '    try { ' + START.lstrip())
            short = short.replace(fill, fill.replace('rows[1:', 'rows[0:'))
            short = short.replace('    }))', '    })) } catch (err:const IndexOutOfBoundsError) { behave @print(81:UInt64) }')
            yield f'{variant}-{label}-short', files, short, '71 81' if direct else '71 73 41'


def check_preparation(name, bc, seed):
    # These clients have just the coordinate and reader calls in test.
    # The separate growth allocation starts after the second marker.
    if not name.endswith(('-0', '-1', '-2')):
        return
    ir = run([CLANG.with_name('llvm-dis'), bc, '-o', '-'], check=True, capture_output=True, text=True).stdout
    functions = re.findall(r'^define .*?^}', ir, re.MULTILINE | re.DOTALL)
    marker = 'print_u64(i64 73)' if seed else 'store i64 73,'
    [body] = [f for f in functions if marker in f]
    preparation, later = body.split(marker)
    coord, read = re.findall(r' = call [^\n]*?(@cod\.(?:proc|method)\.[.\w]+)\(', body)
    assert read in later, name
    [reader] = [f for f in functions if read + '(' in f.splitlines()[0]]
    binding, selection = preparation.split(coord)
    access = 'call ptr @cod_lang_region_address('
    # Only the record edge needs access before coord. After it, access
    # the array header once. Resolve the row in the reader.
    assert binding.count(access) == int(name.startswith('saved-')), name
    assert selection.count(access) == 1 and access in reader, name
    assert 'sub i64' not in preparation and 'sub i64' not in reader, name


if __name__ == '__main__':
    cases = list(clients())
    verify(Path(sys.argv[1]).resolve(), cases, inspect=check_preparation, observed={
        n: int(expected != '71 81') for n, _, _, expected in cases})
