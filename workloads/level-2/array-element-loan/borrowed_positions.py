"""Borrow a word across cleanup, then observe it through the selected target."""
from pathlib import Path
import sys

from check import verify_cases

SOURCE = Path(__file__).with_name('BorrowedReturn.cod').read_text()
CASE = SOURCE.split('    return ')[1].split('\n}')[0]
CHOICE = 'if (true) { try { a } finally { advance(a) } } else { a }'
READ = '''proc readword(a:const UInt64 in O) -> void forall[const owner O] {
    behave @print(81:UInt64)
    behave @print(a)
}
'''
TAKE = '''func take(a:UInt64 in O) -> ref UInt64 in O forall[owner O] { return a }
'''
CHECK = '''proc inspect(ptr a:const UInt64 in O) -> void forall[const owner O] {
    case a of {
        null -> { behave @print(91:UInt64) }
        ref value:const UInt64 in O -> { behave @print(value) }
    }
}
'''


def sample(width, body, result='ptr UInt64 in O', helper=''):
    text = SOURCE.replace('32 ->', f'{width} ->').replace('proc moving', helper + 'proc moving')
    text = text.replace('ptr UInt64 in O', result).replace('return ' + CASE, body)
    if result == 'void':
        text = text[:text.index('    ptr kept')] + '    moving(x)\n}\ndemo();\n'
    elif result.startswith('ref'):
        text = (text[:text.index('    ptr kept')] +
                '    const ref kept = moving(x)\n    behave @print(kept:UInt64)\n    behave @print(x:UInt64)\n}\ndemo();\n')
    if width == 'Lexical':
        setup, call = text.split('    const ref x = make UInt64 in r { 41:UInt64 }\n')
        text = setup.split('    own region')[0] + '    val x <- 41:UInt64\n' + call
    return text


def cases(seed=False):
    for width in (32, 64, 'Lexical'):
        for name, expr in [('Case', CASE), ('If', CHOICE)]:
            prefix = name + str(width)
            for form, body in [('Direct', 'return ' + expr), ('Named', f'const ref k = {expr}\n    return k')]:
                if width != 'Lexical':
                    yield prefix + form, sample(width, body), '73 78 59 59', 1
                yield prefix + form + 'Ref', sample(width, body, 'ref UInt64 in O'), '73 78 59 59', 1
                for mode, op in [('Call', ''), ('Defer', 'defer ')]:
                    arg = expr if form == 'Direct' else 'k'
                    use = body.split('return ')[0] + op + f'readword({arg})'
                    yield prefix + form + mode, sample(width, use, 'void', READ), '73 78 81 59', 1
            if width != 'Lexical':
                join = expr.replace('try { a } finally { advance(a) }', 'a')
                use = f'ptr k:UInt64 in O = {join}\n    inspect(k)'
                yield prefix + 'Incoming', sample(width, use, 'void', CHECK), '73 41', 0
        if width != 'Lexical':
            yield f'Inner{width}', sample(width, 'return ' + CHOICE.replace('try { a }', 'try { take(a) }'),
                                          'ref UInt64 in O', TAKE), '73 78 59 59', 1
            yield f'Small{width}', sample(width, 'return ' + CASE).replace('1048576', '2').replace('1048575', '1'), '73 78 59 59', 0
            yield f'Skip{width}', sample(width, 'return ' + CASE.replace('true of', 'false of')), '73 41 41', 0
            yield f'Protected{width}', sample(width, 'try { return a } finally { advance(a) }'), '73 78 59 59', 1
            yield f'Null{width}', sample(width, 'return null'), '73 91 41', 0
            yield f'Cancel{width}', sample(width, 'return ' + CASE.replace('advance(a)', 'advance(a); return null')), '73 78 91 59', 1
            yield f'IncomingName{width}', sample(width, 'ptr k:UInt64 in O = a\n    inspect(k)', 'void', CHECK), '73 41', 0
            yield f'Forward{width}', sample(width, 'return take(a)', 'ref UInt64 in O', TAKE), '73 41 41', 0
            yield f'DirectTry{width}', sample(width, 'return try { a } finally { advance(a) }'), '73 78 59 59', 1
            for tag, source, trace, moves in [('Empty', 'null', '73 91', 0), ('Moved', CHOICE, '73 78 59', 1)]:
                use = f'ptr k:UInt64 in O = {source}\n    inspect(k)'
                yield f'Incoming{tag}{width}', sample(width, use, 'void', CHECK), trace, moves
            # Each stage admits a different spelling of the nullable arm.
            expr = (CHOICE.replace('else { a }', 'else { behave @print(88:UInt64); null }') if seed else
                    CASE.replace('false -> { a }', 'false -> { behave @print(88:UInt64); null }'))
            yield f'PresentArm{width}', sample(width, 'return ' + expr), '73 78 59 59', 1
            skip = expr.replace('(true)', '(false)').replace('true of', 'false of')
            yield f'AbsentArm{width}', sample(width, 'return ' + skip), '73 88 91 41', 0
        by_value = READ.replace('a:const UInt64 in O', 'a:UInt64').replace(' forall[const owner O]', '')
        for prefix, expr in [('Value', CASE), ('Grouped', f'({CHOICE})')]:
            yield f'{prefix}{width}', sample(width, f'readword({expr})', 'void', by_value), '73 78 81 41', 1


def rejected():
    for name, expr in [('Case', CASE), ('If', CHOICE)]:
        text = sample(32, 'return ' + expr.replace('advance(a)', 'behave @print(78:UInt64)'))
        yield name + 'ReadOnly', text.replace('moving(a:UInt64', 'moving(a:const UInt64'), '    return '
    text = sample(32, 'return ' + CASE.replace('try { a }', 'try { b }'))
    text = text.replace('moving(a:UInt64 in O)', 'moving(a:UInt64 in O, b:UInt64 in P)')
    text = text.replace('ptr UInt64 in O forall[owner O]', 'ptr UInt64 in O forall[owner O, owner P]')
    text = text.replace('    ptr kept:', '    own region s:Store <- make region {}\n'
                        '    const ref y = make UInt64 in s { 23:UInt64 }\n    ptr kept:')
    yield 'OtherOwner', text.replace('moving(x)', 'moving(x, y)'), '    return '


if __name__ == '__main__':
    for tool in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        driver = Path(tool).resolve()
        verify_cases(driver, cases(driver.name == 'cod-seed'), rejected())
