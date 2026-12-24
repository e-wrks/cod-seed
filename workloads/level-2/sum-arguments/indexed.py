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



def controls():
    for product, kind in ((False, 'sum'), (True, 'product')):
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
    observed = {name: int(driver.name != 'cod-seed' or '-0-' not in name)
                for name, *_ in clients() if not name.endswith(('-bounds', '-pick'))}
    verify(driver, [*clients(), *controls()], reason, observed)
