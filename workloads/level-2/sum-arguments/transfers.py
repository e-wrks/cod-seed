"""Write a complete bits sum through the current local reference."""
from pathlib import Path
import sys

from check import HEAD, NESTED, READER, SLOT, arrangements, refusal, verify

INITIAL = 'ref a = make Slot { site <- 17:UInt64 }'
REBIND = 'a = make Slot { site <- 19:UInt64 }'
NAMED = 'const ref src = '+SLOT
READ = 'behave @print(read(a))'
LATE = 'make Slot { site <- { '+REBIND+'; 41:UInt64 } }'
OTHER = 'data Foreign = Other { site:UInt64 } | Empty {};\n'


def demo(*statements):
    return 'proc demo() -> void {\n    '+';\n    '.join(statements)+'\n}\ndemo();\n'


def transfers(seed):
    for tag, files, definitions, call in arrangements(READER):
        prefix = HEAD+definitions
        for label, steps, output in [
                ('Fresh', [INITIAL, 'a <- '+SLOT], '41'),
                ('Named', [INITIAL, NAMED, 'a <- src', 'src <- make Blank', 'behave @print(read(src))'], '91 41'),
                ('Alternatives', ['const '+INITIAL, 'a <- make Blank {}', READ, 'a <- '+SLOT], '91 41'),
                ('After', [INITIAL, REBIND, 'a <- make Slot { site <- read(a) + 22:UInt64 }'], '41'),
                ('AfterNamed', [INITIAL, REBIND, NAMED, 'a <- src'], '41'),
                ('Rebind', [INITIAL, 'a = '+SLOT], '41'),
                ('Readonly', [INITIAL.replace('a =', 'a:const Source ='), 'a <- '+SLOT], None),
                ('Foreign', [INITIAL, 'a <- '+SLOT.replace('Slot', 'Other')], None),
                ('NamedMismatch', [INITIAL, NAMED.replace('Slot', 'Other'), 'a <- src'], None)]:
            body = demo(*steps, READ).replace('read(', call+'(')
            foreign = OTHER if label in ('Foreign', 'NamedMismatch') else ''
            yield tag+label, files, prefix+foreign+body, output

    prefix = READER.split('proc demo')[0]
    for name, steps, output in [
            ('Self', ['a <- a'], '17'),
            ('ReadonlyInput', [NAMED.replace('src =', 'src:const Source ='), 'a <- src'], '41'),
            ('Inner', ['{{ '+NAMED+'; (a <- src):void }}'], '41'),
            ('During', ['a <- '+LATE], '19'),
            ('Result', ['behave @print(read(a <- '+LATE+'))'], '41 19'),
            ('RebindDuring', ['a = '+LATE], '41'),
            ('BadLabel', ['a <- '+SLOT.replace('site', 'bad')], None),
            ('BadType', ['a <- '+SLOT.replace('41:UInt64', 'false')], None)]:
        yield name, {}, prefix+demo(INITIAL, *steps, READ), output

    yield 'FixedRebind', {}, prefix+demo('const '+INITIAL, REBIND, READ), None
    nested = NESTED.split('proc change')[0]
    write = 'a <- make Supply { storage <- make Controller { node <- 1:UInt64 } }'
    yield 'Nested', {}, nested+demo(INITIAL, write, READ), '41'
    copy = ('proc copy(input:const Source in O) -> void forall[const owner O] {\n'
            '    '+INITIAL+'; a <- input; '+READ+'\n}\n')
    yield 'FormalInput', {}, prefix+copy+demo(NAMED, 'copy(src)'), '41'

    chooser = 'proc choose() -> UInt64 { behave @print(71:UInt64); return 41:UInt64 }\n'
    write = 'a <- make Slot { site <- choose() }'
    yield 'Once', {}, prefix+chooser+demo(INITIAL, write, READ), '71 41'
    fault = 'using "std:exceptions" IndexOutOfBoundsError\n'
    throwing = chooser.replace('return 41:UInt64', 'throw IndexOutOfBoundsError(1:UInt64, 0:UInt64)')
    caught = 'try { ('+write+'):void } catch (e:const IndexOutOfBoundsError) { behave @print(73:UInt64) }'
    yield 'Failure', {}, fault+prefix+throwing+demo(INITIAL, caught, READ), '71 73 17'

    for label, count in [('Small', 2), ('Moving', 1048576)]:
        growth = 'const ref g = make Growth('+str(count)+':UInt64, 7:UInt8); assert g[0] == 7:UInt8'
        write = 'a <- make Slot { site <- { '+growth+'; 41:UInt64 } }'
        body = demo('val prior <- 37:UInt64', 'const ref saved = prior', INITIAL, write, READ, 'assert saved == 37:UInt64')
        yield label, {}, prefix+'array Growth[UInt64]:UInt8\n'+body, '41'

    if seed:
        for name, steps, expected in [
                ('Fresh', ['a <- '+SLOT], '41 41'), ('Named', [NAMED, 'a <- src'], '41 41'),
                ('Blank', ['a <- make Blank'], '91 91'), ('Rebind', ['a = '+SLOT], '41 17')]:
            body = demo(INITIAL, 'const ref saved = a', *steps, READ, 'behave @print(read(saved))')
            yield 'Alias'+name, {}, prefix+body, expected


def reason(name):
    if name == 'FixedRebind':
        return 'a fixed reference cannot be rebound'
    if name.endswith('NamedMismatch'):
        return 'operand checking failed (code 2)'
    return refusal(name)


if __name__ == '__main__':
    driver = Path(sys.argv[1]).resolve()
    verify(driver, transfers(driver.name == 'cod-seed'), reason, {'Small': 0, 'Moving': 1})
