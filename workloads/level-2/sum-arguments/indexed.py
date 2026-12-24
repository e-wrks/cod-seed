"""Exercise a readonly row argument across effects in the next input."""
from pathlib import Path
import sys

from check import HERE, verify

SOURCE = (HERE / 'Indexed.cod').read_text()
WRITE = 'rows[1:UInt64] <- make Present { n <- 59:UInt64 }'
START = '    behave @print(read('
CALL = 'read(rows[coord()], {'


def client(route, product, width, variant):
    code = SOURCE
    if variant == 'bounds':
        code = 'using "std:exceptions" IndexOutOfBoundsError\n' + code
        code = code.replace('return 1:UInt64', 'return 3:UInt64')
        code = code.replace(START, '    try { behave @print(read(').replace(
            '    }))', '    })) } catch (err:const IndexOutOfBoundsError) { behave @print(81:UInt64) }')
    if variant == 'tag':
        code = code.replace(WRITE, 'rows[1:UInt64] <- make Absent')
    if variant == 'rebind':
        code = code.replace(START, '    ref spare = make Rows(2:UInt64, make Absent)\n' + START)
        code = code.replace(WRITE, 'rows = spare')
    if variant == 'pick':
        code = code.split('proc coord')[0].replace(', dummy:UInt64', '') + """
func pick(rows:const Rows in A, i:UInt64) -> UInt64 forall[const owner A] {
    return read(rows[i])
}
proc demo() -> void {
    ref rows = make Rows(2:UInt64, make Absent)
    rows[1:UInt64] <- make Present { n <- 41:UInt64 }
    behave @print(pick(rows, 1:UInt64))
}
demo();
"""
    if variant == 'forward':
        code = code.replace('proc coord', '''func relay(r:const Row in O, input:UInt64) -> UInt64 forall[const owner O] {
    return read(r, input)
}
proc coord''').replace(CALL, 'relay(rows[coord()], {')
    if width:
        code = code.replace('proc demo() -> void {', f'''region Store {{}}
proc demo() -> void {{
    own region g:Store <- make region({width} -> ptr_bits) {{}}''')
        code = code.replace('make Absent)', 'make Absent) in g').replace('7:UInt8)\n', '7:UInt8) in g\n')
    if product:
        code = code.replace(' = Present { n:UInt64, } | Absent {};', ' { n:UInt64, }')
        code = code.replace('case r of { Present { val n <-, } -> n; Absent -> 0:UInt64 }', 'r.n')
        code = code.replace('make Absent', 'make Row { n <- 0:UInt64 }').replace('make Present', 'make Row')
    if route == 'local':
        return {}, code
    prefix, rest = code.split('data Row ', 1)
    rows, body = rest.split('func read', 1)
    files = {'Rows.cod': 'export data Row ' + rows.replace('array Rows', 'export array Rows')}
    select = 'using "./Rows.cod" Row' + ('' if product else ' { Present, Absent }') + ';\nusing "./Rows.cod" Rows;\n'
    if route == 'beside':
        return files, prefix + select + 'func read' + body
    reader, entry = body.split('\n}\n', 1)
    files['Read.cod'] = select + 'export func read' + reader + '\n}\n'
    name = 'Read'
    if route == 'via':
        files['Via.cod'] = 'using "./Read.cod" read; export read;\n'
        name = 'Via'
    return files, prefix + select + f'using "./{name}.cod" read;\n' + entry


def clients():
    yield from mixed_inputs()
    results = dict(write='71 73 59', forward='71 73 59', rebind='71 73 41',
                   bounds='71 81', tag='71 73 0', pick='41')
    for route in ('local', 'beside', 'direct', 'via'):
        for kind in ('sum', 'product'):
            for width in (0, 32, 64):
                for variant, expected in results.items():
                    if variant == 'tag' and kind == 'product':
                        continue
                    if variant not in ('write', 'pick') and route != 'direct':
                        continue
                    files, entry = client(route, kind == 'product', width, variant)
                    yield f'{route}-{kind}-{width}-{variant}', files, entry, expected

def mixed_inputs():
    # Both loans keep their own live targets across the last argument.
    for variant in ('write', 'bounds'):
        files, code = client('via', False, 0, variant)
        reader = files['Read.cod'].replace('dummy:UInt64', 's:const Row in O, dummy:UInt64')
        files['Read.cod'] = reader.replace('return case r', 'val a <- case r').replace(
            '\n}', """
    val b <- case s of { Present { val n <-, } -> n; Absent -> 0:UInt64 }
    return a * 100:UInt64 + b
}""")
        entry = code.replace('    ref rows =', '    ref held = make Present { n <- 19:UInt64 }\n    ref rows =')
        entry = entry.replace(WRITE, 'held <- make Present { n <- 29:UInt64 }\n        ' + WRITE)
        for order, pair, result in [('xy', 'held, rows[coord()]', '2959'), ('yx', 'rows[coord()], held', '5929')]:
            expected = '71 81' if variant == 'bounds' else '71 73 ' + result
            yield f'mixed-{order}-0-{variant}', files, entry.replace(CALL, f'read({pair}, {{'), expected


def field_inputs():
    # Like same_member_name(..., caps.members[i], ...), select a row
    # from a record formal. The coordinate can replace the array field.
    for product, kind in ((False, 'sum'), (True, 'product')):
        empty = 'make Row { n <- 0:UInt64 }' if product else 'make Absent'
        for width in (32, 64):
            for variant, expected in [('write', '71 73 59'), ('replace', '71 73 41'), ('bounds', '71 81')]:
                files, source = client('direct', product, width, variant)
                header, demo = source.split('proc demo() -> void {')
                setup, call = demo.split('    rows[1:UInt64] <- ', 1)
                fill, call = call.split('\n', 1)
                call = call.split('}\ndemo();')[0].replace('rows[', 'table.rows[').replace('in g', 'in A')
                if variant == 'replace':
                    call = f'    ref spare = make Rows(2:UInt64, {empty}) in A\n' + call.replace(
                        'table.rows[coord()]', 'table.rows[{ table.rows = spare; coord() }]')
                entry = header + f"""data Table {{ marker:UInt64, ref rows:Rows, }}
proc test(table:Table in A) -> void forall[owner A] {{
{call}}}
proc demo() -> void {{{setup}    rows[1:UInt64] <- {fill}
    ref table = make Table in g {{ marker <- 7:UInt64; rows = rows }}
    test(table)
}}
demo();
"""
                yield f'field-{kind}-{width}-{variant}', files, entry, expected
                named = entry.replace('forall[owner A] {', 'forall[owner A] {\n    const ref arguments = table.rows')
                named = named.replace('read(table.rows[', 'read(arguments[')
                yield f'named-field-{kind}-{width}-{variant}', files, named, expected


def relay_inputs():
    # A receives the array view and a separate fixed target. At read
    # the fixed target needs its own view again, in either written order.
    source = """default UInt64
using symbol "std:io" @print
data Row = Present { n:UInt64, } | Absent {};
array Rows[UInt64]:Row
func read(x:const Row in L, y:const Row in R) -> UInt64 forall[const owner L, const owner R] {
    val a <- case x of { Present { val n <-, } -> n; Absent -> 0:UInt64 }
    val b <- case y of { Present { val n <-, } -> n; Absent -> 0:UInt64 }
    return a * 100:UInt64 + b
}
func relay(x:const Row in A, rows:const Rows in A) -> UInt64 forall[const owner A] {
    return read(x, rows[1:UInt64])
}
proc demo() -> void {
    ref rows = make Rows(2:UInt64, make Absent)
    rows[0:UInt64] <- make Present { n <- 17:UInt64 }
    rows[1:UInt64] <- make Present { n <- 41:UInt64 }
    const ref held = make Present { n <- 19:UInt64 }
    behave @print(relay(held, rows))
}
demo();
"""
    for order, code, trace in [('xy', source, '1941'),
                               ('yx', source.replace('read(x, rows[1:UInt64])', 'read(rows[1:UInt64], x)'), '4119')]:
        yield 'separate-' + order, {}, code, trace
        shared = code.replace('Row in R', 'Row in L').replace('const owner L, const owner R', 'const owner L')
        yield 'shared-' + order, {}, shared, trace

    # One signature accepts all four placement combinations, including
    # when a final scalar loan carries the role's ordinary storage view.
    reader = source.split('func relay')[0].replace('Row in R', 'Row in L').replace(
        'const owner L, const owner R', 'const owner L')
    setup = 'proc demo()' + source.split('proc demo()')[1].split('    behave @print')[0]
    setup += """    const ref other = make Present { n <- 23:UInt64 }
    val marker <- 1:UInt64
"""
    pairs = ('held, rows[1:UInt64]', 'rows[1:UInt64], held', 'held, other', 'rows[0:UInt64], rows[1:UInt64]')
    for tag, extra, result in [('pair', '', '1941 4119 1923 1741'), ('third', ', marker', '1942 4120 1924 1742')]:
        head = reader
        if extra:
            head = reader.replace('Row in L) ->', 'Row in L, marker:const UInt64 in L) ->').replace(
                '100:UInt64 + b', '100:UInt64 + b + marker')
        calls = ''.join(f'    behave @print(read({pair}{extra}))\n' for pair in pairs)
        yield 'shared-' + tag, {}, head + setup + calls + '}\ndemo();\n', result


def controls():
    yield "receipt", {}, (HERE / "Receipt.cod").read_text(), "17 41"
    yield from relay_inputs()
    for product, kind in ((False, 'sum'), (True, 'product')):
        for width in (0, 32, 64):
            files, source = client('direct', product, width, 'pick')
            slot = source.replace('pick(rows:const Rows', 'pick(ref var rows:Rows').replace('const owner A', 'owner A')
            yield f'slot-{kind}-{width}', files, slot, '41'
        _, pick = client('local', product, 0, 'pick')
        other = 'data Other ' + ('{ n:UInt64, }' if product else '= Also { n:UInt64, } | None {};')
        wrong = pick.replace('func read(r:const Row', other + '\nfunc read(r:const Other')
        wrong = wrong[:wrong.index('    return ')] + '    return 0:UInt64\n}' + pick[pick.index('\nfunc pick'):]
        yield kind + '-nominal', {}, wrong, None
        yield kind + '-index', {}, pick.replace('rows[i]', 'rows[false]'), None
        if product:
            write = pick.replace('r:const Row', 'r:Row').replace('const owner O', 'owner O')
            yield 'product-write', {}, write, None

    # The array needs the shared view even if its formal comes second.
    token = (HERE / 'Token.cod').read_text()
    named = token.replace('    mark_delimiter(tokens, 0:UInt64, make MatchedDelimiter { closing <- 41:UInt64 })',
                          '''    const ref held = make MatchedDelimiter { closing <- 41:UInt64 }
    mark_delimiter(tokens, 0:UInt64, held)''')
    head = 'tokens:Tokens in T, at:UInt64, link:const DelimiterLink in L'
    forward = named.replace('    mark_delimiter(tokens,', '    forward(tokens,').replace('proc demo()', f'''func forward({head}) -> void ∀[owner T, const owner L] {{
    mark_delimiter(tokens, at, link)
}}
proc demo()''')
    for tag, body in (('named', named), ('forward', forward)):
        yield 'token-' + tag, {}, body, '41 11 19'
        shared = body.replace('owner T, const owner L', 'owner T')
        yield 'array-first-' + tag, {}, shared.replace('DelimiterLink in L', 'DelimiterLink in T'), '41 11 19'
        reverse = shared.replace(head, 'link:const DelimiterLink in T, at:UInt64, tokens:Tokens in T')
        reverse = reverse.replace('(tokens, 0:UInt64, held)', '(held, 0:UInt64, tokens)')
        yield 'array-last-' + tag, {}, reverse.replace('(tokens, at, link)', '(link, at, tokens)'), '41 11 19'


def reason(name):
    return 'code 7' if name == 'product-write' else 'code 2'


if __name__ == '__main__':
    driver = Path(sys.argv[1]).resolve()
    cases = [*clients(), *field_inputs()]
    observed = {name: int(driver.name != 'cod-seed' or '-0-' not in name)
                for name, *_ in cases if not name.endswith(('-bounds', '-pick'))}
    verify(driver, [*cases, *controls()], reason, observed)
