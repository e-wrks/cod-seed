"""CoD v0.8.2, Establishing a callable result. Run from the build checkout."""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys

from missing import checked, trusted


def scalar_pairs():
    """Yield label, omitted source, written source, expected stdout tokens."""
    imports = '''using symbol "std:io" @print;
using "std:exceptions" MissingReturnError;
'''
    show = '''proc show(flag:bool) -> void {
    try { behave @print(price(flag):UInt64) } catch (e:const MissingReturnError) { behave @print(91:UInt64) }
}
show(true);
show(false);
'''
    def pair(label, body, result, output, caller=show, promise=False, tags=None):
        head = imports
        if promise:
            head += 'func price(flag:bool) -> ' + result + ';\n'
        if tags:
            for index, typ in enumerate(tags, 1):
                head += f'func tag(n:{typ}) -> UInt64 {{ return {index}:UInt64 }}\n'
            caller = show.replace('price(flag)', 'tag(price(flag))')
        def source(annotation):
            return head + 'func price(flag:bool)' + annotation + ' { ' + body + ' }\n' + caller
        return label, source(''), source(' -> ' + result), output

    examples = {
        'literal': ('42:UInt8', 'UInt8', '42 42'),
        'shortcut': ('return 42:UInt8', 'UInt8', '42 42'),
        'local': ('val a <- 42:UInt8; a', 'UInt8', '42 42'),
        'expression': ('41:UInt8 + 1:UInt8', 'UInt8', '42 42'),
        'bool': ('flag', 'bool', '1 0'),
        'if': ('if (flag) { 42:UInt8 } else { 43:UInt8 }', 'UInt8', '42 43'),
        'case': ('case flag of { true -> { 42:UInt8 }; false -> { 43:UInt8 } }', 'UInt8', '42 43'),
        'try': ('try { 42:UInt8 } finally { {} }', 'UInt8', '42 42'),
        'early': ('if (flag) { return 42:UInt8 }; 43:UInt8', 'UInt8', '42 43'),
        'iffy': ('if (flag) { return 42:UInt8 } else { return 43:UInt8 }', 'UInt8', '42 43'),
        'partial': ('if (flag) { return 42:UInt8 }', 'UInt8', '42 91'),
        'recur': ('if (flag) { return 42:UInt8 }; price(true)', 'UInt8', '42 42'),
        'recur2': ('if (flag) { price(false) } else { 42:UInt8 }', 'UInt8', '42 42'),
        'recur3': ('if (flag) { return price(false) }; 42:UInt8', 'UInt8', '42 42'),
        'add': ('if (flag) { return 42:UInt8 }; 1:UInt8 + price(true)', 'UInt8', '42 43'),
        'tryrep': ('try { return 42:UInt8 } finally { return 43:UInt8 }', 'UInt8', '43 43'),
        'defer': ('defer { return 43:UInt8 }; 42:UInt8', 'UInt8', '43 43'),
        'deferif': ('defer { if returning (val n) { return n } }; 42:UInt8', 'UInt8', '42 42'),
        'defer9': ('defer { if returning (val n) { return 9:UInt64 } }; 7:UInt32', 'UInt64', '9 9'),
        'childtail': ('{{ 42:UInt8 }}', 'UInt8', '42 42'),
        'retchild': ('return {{ return 42:UInt8 }}', 'UInt8', '42 42'),
    }
    for name, (body, result, output) in examples.items():
        caller = show.replace('price(flag)', 'if (price(flag)) { 1:UInt64 } else { 0:UInt64 }') if result == 'bool' else show
        yield pair(name, body, result, output, caller)
    for name in ('literal', 'shortcut', 'bool', 'case', 'try', 'childtail'):
        body, result, _ = examples[name]
        calls = 'proc demo() -> void { price(true); price(false); behave @print(91:UInt64) }\ndemo();\n'
        yield pair(name+'-stmt', body, result, '91', calls)
        yield pair(name+'-unused', body, result, '91', 'behave @print(91:UInt64);\n')
    for use, code in [
        ('init', 'val n <- price(flag); behave @print(n:UInt64)'),
        ('init8', 'val n:UInt8 <- price(flag); behave @print(n:UInt64)'),
        ('disc', 'price(flag):void; behave @print(91:UInt64)'),
        ('bare', 'behave @print(price(flag))'),
    ]:
        result = 'UInt64' if use == 'bare' else 'UInt8'
        caller = 'proc show(flag:bool) -> void { ' + code + ' }\nshow(true); show(false);\n'
        yield pair('tail-'+use, '42:'+result, result, '91 91' if use == 'disc' else '42 42', caller)
    for name in ('literal', 'shortcut', 'recur'):
        yield pair('promise-'+name, *examples[name], promise=True)
    yield pair('tag-narrow', '42:UInt8', 'UInt8', '1 1', tags=('UInt8', 'UInt64'))
    yield pair('tag-wide', '42:UInt64', 'UInt64', '2 2', tags=('UInt8', 'UInt64'))
    for name, a, b, narrow, result in [
        ('u64', '17:UInt32', '4294967301:UInt64', 'UInt32', 'UInt64'),
        ('uf', '16777217:UInt32', '19.0:Float32', 'Float32', 'Float64'),
    ]:
        for order, (first, last) in enumerate([(a, b), (b, a)]):
            output = ' '.join(x.split(':')[0].split('.')[0] for x in (first, last))
            prefix = 'if (flag) { return ' + first + ' }; '
            yield pair(name+'-separate'+str(order), prefix+'return '+last, result, output)
            label = name+'-early'+str(order)
            yield pair(label, prefix+last, result, output)
            yield pair(label+'Tag', prefix+last, result, '2 2', tags=(narrow, result))


def dependent_calls():
    # The argument to tag belongs to a second inferred definition.
    for typ, trace in [('UInt8', '1'), ('UInt64', '2')]:
        leaf = f'func leaf() {{ 42:{typ} }}'
        for result, body, expected in [('Overload', 'tag(leaf())', trace), ('Forward', 'return leaf()', '42')]:
            relay = 'func price() { ' + body + ' }'
            for order, pair in [('First', (leaf, relay)), ('Last', (relay, leaf))]:
                yield result + typ + order, """using symbol "std:io" @print;
func tag(n:UInt8) -> UInt64 { 1:UInt64 }
func tag(n:UInt64) -> UInt64 { 2:UInt64 }
""" + '\n'.join(pair) + '\nbehave @print(price():UInt64);\n', expected
    yield 'RecursiveWiden', """using symbol "std:io" @print;
func price(n:UInt64) {
    if (n == 0:UInt64) { return 42:UInt8 }
    if (n == 1:UInt64) { return price(2:UInt64) }
    return 700:UInt64
}
behave @print(price(0:UInt64));
behave @print(price(1:UInt64));
""", '42 700'
    for label, body, answer in [
        ('Nominal', 'if (flag) { return 17:Line }; 19:Line', '17 19'),
        ('NominalTry', 'try { 17:Line } finally { {} }', '17 17'),
    ]:
        yield label, """using symbol "std:io" @print;
type Line =: UInt32
func price(flag:bool) { """ + body + """ }
behave @print(price(true):UInt64);
behave @print(price(false):UInt64);
""", answer


def controls(seed):
    yield from dependent_calls()
    for label, omitted, written, trace in scalar_pairs():
        if seed and label == 'partial':
            continue
        yield label + 'Omitted', omitted, trace
        yield label + 'Written', written, trace
        if label in ('literal', 'tag-narrow', 'tag-wide', 'uf-early0Tag', 'defer9'):
            # The enclosing call must wait for the selected price definition.
            rows = omitted.splitlines()
            price = next(i for i, row in enumerate(rows) if row.startswith('func price'))
            definition = rows.pop(price)
            rows.insert(len(rows) - 2, definition)
            yield label + 'Later', '\n'.join(rows) + '\n', trace
        if label == 'recur2':
            yield 'RecursiveOther', omitted.replace('price(false) } else { 42:UInt8',
                                                    '42:UInt8 } else { price(true)'), trace
        if label == 'literal':
            yield 'Procedure', omitted.replace('func price', 'proc price').replace(
                '42:UInt8', 'if (flag) { return 42:UInt8 }; return 43:UInt8'), '42 43'
            yield 'Replacement', omitted.replace(
                '42:UInt8', 'try { return 42:UInt8 } finally { if (flag) { return 43:UInt8 } }'), '43 42'


def refusals():
    header = 'using symbol "std:io" @print;\nusing "std:exceptions" IndexOutOfBoundsError;\n'
    for name, body in [
        ('Self', 'return f(flag)'),
        ('Replaced', 'try { return 42:UInt8 } finally { throw IndexOutOfBoundsError(1:UInt64,0:UInt64) }'),
    ]:
        yield name, header + 'func f(flag:bool) { ' + body + ' }\nbehave @print(91:UInt64);\n', 3, 6, 'operand checking failed (code 4)'
    for name, body, column in [
        ('Dead', 'if (false) { return 42:UInt8 }', 41),
        ('DeadSelf', 'if (false) { return 42:UInt8 }; return f(flag)', 41),
        ('DeadWidth', 'if ((false)) { return 100:UInt64 }; 42:UInt8', 43),
        ('DeadSuffix', 'return 42:UInt8; return 100:UInt64', 45),
    ]:
        yield name, header + 'func f(flag:bool) { ' + body + ' }\nbehave @print(91:UInt64);\n', 3, column, 'operand checking failed (code 10)'
    yield 'BoolUse', header + """func f() { 42:UInt8 }
proc g() -> void { val n:bool <- f(); behave @print(91:UInt64) }
g();
""", 4, 20, 'operand checking failed (code 2)'
    for name, body, message in [
        ('BinderOnly', 'defer { if returning (val n) { return n } }',
         'this return pattern needs an independently completed scalar value result'),
        ('BinderWidth', 'defer { if returning (val n:UInt32) { return 9:UInt64 } }; 7:UInt32',
         'return pattern type cannot match the completed result type'),
    ]:
        yield name, header + 'func f(flag:bool) { ' + body + ' }\nbehave @print(91:UInt64);\n', 3, 32, message


def verify(driver):
    seed = driver.name == 'cod-seed'
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / '.cod/packages').mkdir(parents=True)
        source = root / '__main__.cod'
        for name, text, answer in controls(seed):
            source.write_text(text)
            (trusted if seed else checked)(driver, source, root, name, answer)
        if not seed:
            for name, text, line, column, message in refusals():
                source.write_text(text)
                checked(driver, source, root, name, line=line,
                        diagnostic=(column, 'error: ' + message))


if __name__ == '__main__':
    verify(Path(sys.argv[1]).resolve())
