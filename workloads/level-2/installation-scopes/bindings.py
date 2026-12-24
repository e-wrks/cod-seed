"""Availability of one symbol vs the activation reached at the use."""
from pathlib import Path
import sys

from supply import verify_cases

HEADER = '''default UInt64
using symbol "std:io" @print
'''
CELL = 'ref symbol @cell:UInt64 in O forall[owner O];\n'
VIEW = '''view Cell { val a:UInt64 }
view symbol @slot:Cell;
func init(n:UInt64) -> Cell { return { n -> a } }
'''
EXIT = '''here symbol @reject() -> ⊥;
proc read() -> void { behave @reject() }
'''
NAMED = '''proc symbol @step() -> UInt64;
val symbol @rate:UInt64;
proc @step() -> UInt64 { return @rate }
'''
INLINE = 'proc symbol @step() -> UInt64;\n'
TAX = 'val symbol @tax:UInt64;\n'
OTHERS = {
    'If': 'if (flag) { effect @tax <- 3:UInt64 }',
    'Case': 'case flag of { true -> { effect @tax <- 3:UInt64 }; false -> {} }',
    'Try': 'try { effect @tax <- 3:UInt64 } finally {}',
}
WRITE = 'defer { @cell <- 59:UInt64 }'
WATCH = 'defer { behave @print(a); behave @print(b) }'
SWITCH = 'if (flag) { effect @cell = b }'
LOOP = 'for (i in 0 .. 1) { %s }'
ONCE = 'proc once(here body() -> void) -> void { body() }\n'


def demo(declarations, *items, result='void'):
    call = 'demo(%s)' if result == 'void' else 'behave @print(demo(%s))'
    return (HEADER + declarations + 'proc demo(flag:bool) -> '+result+' {\n    ' +
            ';\n    '.join(items)+'\n}\n'+call % 'false'+';\n'+call % 'true'+';\n')


def word_selections(size):
    grow = (f'const ref more = make Growth({size}:UInt64, 7:UInt8); '
            f'assert more[{size-1}:UInt64] == 7:UInt8')
    decl = 'array Growth[UInt64]:UInt8\n'+CELL
    a, b = 'val a <- 17:UInt64', 'val b <- 41:UInt64'
    first, second = 'const ref first = a', 'const ref second = b'

    def moving(*items, loans=(first, second)):
        return demo(decl, a, b, *loans, 'effect @cell = a', *items)

    for label, loans in [('None', ()), ('First', (first,)), ('Second', (second,)), ('Both', (first, second))]:
        yield 'After'+label, moving(WATCH, SWITCH, WRITE, grow, loans=loans), '59 41 17 59'
    yield 'Before', moving(WATCH, WRITE, SWITCH, grow), '59 41 17 59'
    read = 'behave @print(@cell)'
    yield 'Read', moving(SWITCH, grow, read), '17 41'
    pair = 'behave @print(a); behave @print(b)'
    yield 'Write', moving(SWITCH, '@cell <- { '+grow+'; 59:UInt64 }', pair), '59 41 17 59'
    yield 'Reinstall', moving('@cell <- { effect @cell = b; '+grow+'; 59:UInt64 }', pair, read), '59 41 41 59 41 41'
    shadow = '{{ val c <- 37:UInt64; effect @cell = c; @cell <- 53:UInt64; behave @print(c) }}'
    yield 'Restore', moving(shadow, grow, '@cell <- 59:UInt64', pair, read), '53 59 41 59 53 59 41 59'
    yield 'RestoreOuter', moving('{{ effect @cell = b; '+read+' }}', grow, '@cell <- 59:UInt64', pair, read), '41 59 41 59 41 59 41 59'
    mutate = 'effect @cell = b; a <- 59:UInt64; b <- 73:UInt64; '
    for mode, formal, owners in [('Borrow', 'const UInt64 in O', ' forall [const owner O]'),
                                 ('Value', 'UInt64', '')]:
        for label, text in [('', ''), ('Changed', mutate)]:
            callee = f'func read(n:{formal}, last:UInt64) -> UInt64{owners} {{ return n }}\n'
            body = moving(SWITCH, 'behave @print(read(@cell, { '+text+grow+'; 3:UInt64 }))')
            yield mode+label, body.replace('proc demo', callee+'proc demo'), ('59 73' if text and mode=='Borrow' else '17 41')
    extra = '''region Store {}
func read(n:const UInt64 in O, last:UInt64) -> UInt64 forall [const owner O] { return n }
'''
    output = '; '.join('behave @print(read('+x+', 5:UInt64))' for x in ('a', 'b', 'first', 'c'))
    current = 'behave @print(read(@cell, { '+mutate+grow+'; 3:UInt64 }))'
    for name, order, trace in [
        ('Prior', [output, current], '17 41 17 83 59 17 41 17 83 73'),
        ('Later', [current, output], '59 59 73 59 83 73 59 73 59 83'),
    ]:
        body = moving('own region r:Store <- make region {}; const ref c = make UInt64 in r { 83:UInt64 }', SWITCH, *order)
        yield 'Mixed'+name, body.replace('proc demo', extra+'proc demo'), trace


def pointer_selections(size):
    grow = (f'const ref more = make Growth({size}:UInt64, 7:UInt8); '
            f'assert more[{size-1}:UInt64] == 7:UInt8')
    decl = 'array Growth[UInt64]:UInt8\n'+CELL+'ptr symbol @limit:const UInt64 in O forall[const owner O];\n'
    a = 'val a <- 17:UInt64'
    present, absent = 'effect @limit = a', 'effect @limit = null in here'
    select = 'behave @print(case @limit of { null -> 91:UInt64; ref x -> x })'
    for label, loan in [('Alias', 'const ref first = a'), ('Effect', 'effect @cell = a')]:
        yield 'Ptr'+label, demo(decl, a, loan, present, grow, select), '17 17'
    yield 'PtrBoth', demo(decl, a, 'effect @cell = a', 'if (flag) { '+present+' } else { '+absent+' }',
                          grow, select), '91 17'
    reinstall = select.replace('ref x -> x', 'ref x -> { effect @limit = b; a <- 59:UInt64; x }')
    yield 'PtrChanged', demo(decl, a, 'val b <- 41:UInt64', 'effect @cell = a', present, grow, reinstall,
                             select.replace('x -> x', 'y -> y')), '59 41 59 41'
    decl += ('proc grow(mark:UInt64 in O) -> void forall [owner O] { '+
             grow.replace('); assert', ') in O; assert')+' }\n')
    capture = ('case @limit of { null -> { behave @print(81:UInt64) }; ref x -> { '+absent+'; '+
               'grow(a); a <- 59:UInt64; behave @print(x) } }')
    yield 'PtrSaved', demo(decl, a, present, capture, select), '59 91 59 91'


def cases(seed):
    a, b = 'val a <- 17:UInt64', 'val b <- 41:UInt64'
    for label, items, pair in [
        ('Before', [WRITE, SWITCH], '59 41 17 59'),
        ('After', [SWITCH, WRITE], '59 41 17 59'),
        ('Once', [LOOP % WRITE, SWITCH], '59 41 17 59'),
        ('Restored', ['{{ '+SWITCH+' }}', WRITE], '59 41 59 41'),
    ]:
        yield 'Cell'+label, demo(CELL, a, b, 'effect @cell = a', WATCH, *items), pair
    for kind in ['perform', 'behave']:
        read = 'behave @print('+kind+' @step())'
        replay = kind == 'perform'
        prior = 'effect @rate <- 17:UInt64'
        first = 'effect proc @step'
        second = 'effect @rate <- 41:UInt64; '+first
        current = 'effect @rate <- 59:UInt64'
        branch = 'if (flag) { '+second+' }'
        answer = '17 41' if replay else '59 59'
        yield kind+'Rate', demo(NAMED, prior, first, branch, current, read), answer
        yield kind+'Restore', demo(NAMED, prior, first, branch, current, read, 'behave @print(@rate)'), (
            '17 59 41 59' if replay else '59 59 59 59')
        yield kind+'Arms', demo(NAMED, prior, branch+' else { '+first+' }', current, read), answer
        yield kind+'Scoped', demo(NAMED, prior, first, '{{ '+branch+' }}', current, read), (
            '17 17' if replay else '59 59')
        other = 'effect proc @step() -> UInt64 { return 83:UInt64 }; behave @print(behave @step())'
        separate = 'proc other() -> void { '+other+' }\n'
        two = demo(NAMED, prior, first, branch, current, read, 'behave @print(@rate)')
        restored = '17 59 41 59' if replay else '59 59 59 59'
        for placement in ['Before', 'After']:
            marker = 'proc demo' if placement == 'Before' else 'demo(false)'
            yield kind+placement, two.replace(marker, separate+marker)+'other();\n', restored+' 83'
        yield kind+'Later', demo(NAMED, prior, first, branch, current, read,
                                'behave @print(@rate)', other), (
            '17 59 83 41 59 83' if replay else '59 59 83 59 59 83')
        if not seed:
            yield kind+'Inner', demo(NAMED, prior, first, '{{ '+other+' }}', branch, current, read), (
                '83 17 83 41' if replay else '83 59 83 59')
            yield kind+'Missing', demo(NAMED, prior, branch, current, read), None

    ptr = 'ptr symbol @limit:const UInt64 in O forall[owner O];\n'
    absent = 'effect @limit = null in here'
    present = 'effect @limit = a'
    select = 'behave @print(case @limit of { null -> 91:UInt64; ref x -> x })'
    choose = 'if (flag) { '+present+' } else { '+absent+' }'
    if not seed:
        yield 'PointerValue', demo(ptr, a, choose, select), '91 17'
    select = select.replace('ref x -> x', '_ -> 17:UInt64')
    yield 'Pointer', demo(ptr, a, choose, select), '91 17'
    yield 'PointerDrain', demo(ptr, a, choose, 'defer { '+select+' }'), '91 17'
    if not seed:
        yield 'PointerMissing', demo(ptr, a, 'if (flag) { '+absent+' }', select), None
        yield 'HereDeparture', demo(EXIT, 'defer { read() }', 'if (flag) { return 91:UInt64 }',
                                    'effect @reject = () => { return 17:UInt64 }',
                                    'return 91:UInt64', result='UInt64'), None
        yield 'HereRepeat', HEADER+EXIT+'''proc recurse(n:UInt64) -> UInt64 {
    effect @reject = () => { return n };
    if (n == 17:UInt64) { behave @print(recurse(41:UInt64)) }
    read()
    return 91:UInt64
}
behave @print(recurse(17:UInt64));
''', '41 17'
        yield 'HereChoice', demo(EXIT, 'if (flag) { effect @reject = () => { return 41:UInt64 } } '
                                 'else { effect @reject = () => { return 17:UInt64 } }', 'defer read()',
                                 'return 91:UInt64', result='UInt64'), '17 41'
        yield 'ViewChoice', demo(VIEW, 'view a := init(17:UInt64)', 'view b := init(41:UInt64)',
                                 'if (flag) { effect @slot = b } else { effect @slot = a }',
                                 'defer { behave @print(@slot.a) }'), '17 41'
        yield 'ReadOnly', demo(CELL.replace(':UInt64 in', ':const UInt64 in')+TAX,
                               a, 'effect @cell = a', OTHERS['If'], WRITE), None
        yield 'Mixed', demo(NAMED, prior, first,
                            'if (flag) { effect proc @step() -> UInt64 { return 83:UInt64 } }',
                            current, 'behave @print(behave @step())'), None
        yield 'InlineMissing', demo(INLINE, 'if (flag) { effect proc @step() -> UInt64 { return 83:UInt64 } }',
                                    'behave @print(behave @step())'), None

    kinds = [('Ref', CELL, a, 'effect @cell = a', 'behave @print(@cell)', 'void')]
    if not seed:
        kinds += [('View', VIEW, 'view a := init(17:UInt64)', 'effect @slot = a', 'behave @print(@slot.a)', 'void'),
                  ('Here', EXIT, '{}', 'effect @reject = () => { return 17:UInt64 }', 'read()', 'UInt64')]
    for family, decl, setup, install, read, result in kinds:
        suffix = ['return 91:UInt64'] if result != 'void' else []
        delayed = 'defer { '+read+' }'
        for label, control in OTHERS.items():
            for tag, use in [('Read', read), ('Block', delayed)]:
                yield family+label+tag, demo(decl+TAX, setup, install, control, use, *suffix, result=result), '17 17'
        for label, code in [('Loop', LOOP), ('Scope', '{{ %s }}'), ('Supplier', 'once() { %s }')]:
            yield family+label, demo(decl+ONCE, setup, install, code % delayed, *suffix, result=result), '17 17'
        conditional = 'if (flag) { '+delayed+'; '+install+' }'
        yield family+'Conditional', demo(decl, setup, conditional, *suffix, result=result), (
            '91 17' if suffix else '17')
        if not seed:
            yield family+'Missing', demo(decl, setup, 'if (flag) { '+install+' }', read, *suffix, result=result), None
            yield family+'NoDrainSupply', demo(decl, setup, delayed, 'if (flag) { '+install+' }', *suffix, result=result), None

    for label, control in OTHERS.items():
        yield 'Inline'+label, demo(INLINE+TAX, a, 'effect proc @step() -> UInt64 { return 17:UInt64 }',
                                   control, 'behave @print(behave @step())'), '17 17'
    for label, decl, install, read in [
        ('Reference', CELL, 'effect @cell = a', '@cell'),
        ('Replay', NAMED, 'effect @rate <- n; effect proc @step', 'perform @step()'),
        ('Handler', INLINE, 'effect proc @step() -> UInt64 { return n }', 'behave @step()'),
    ]:
        yield label+'Reentry', HEADER+decl+'''proc recurse(n:const UInt64) -> void {
    val a <- n;
    '''+install+''';
    if (n == 17:UInt64) { recurse(41:UInt64) }
    behave @print('''+read+''')
}
recurse(17:UInt64);
''', '41 17'


if __name__ == '__main__':
    diagnostics = {label: 'no installed here symbol' for label in
                   ('HereMissing', 'HereNoDrainSupply', 'HereDeparture')}
    diagnostics.update({label: 'needs a checked handler' for label in
                        ('performMissing', 'behaveMissing', 'InlineMissing')})
    diagnostics['ReadOnly'] = 'A writable place is required'
    diagnostics['Mixed'] = 'operand checking failed (code 11)'
    for path in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        driver = Path(path).resolve()
        seed = driver.name == 'cod-seed'
        verify_cases(driver, cases(seed), {}, diagnostics)
        words = []
        moves = {}
        for size in (2, 1048576):
            for name, text, trace in word_selections(size):
                label = name+str(size)
                words.append((label, text, trace))
                fixed = seed and name in ('Restore', 'RestoreOuter')
                moves[label] = 0 if size == 2 or fixed else 2
            if not seed:
                for name, text, trace in pointer_selections(size):
                    label = name+str(size)
                    words.append((label, text, trace))
                    moves[label] = 0 if size == 2 else 2
        verify_cases(driver, words, {}, moves=moves)
