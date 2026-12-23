"""A retained branch selection has the same meaning in a fresh or existing slot."""
from pathlib import Path
import sys

from case_results import SELECT, CHOICE, GROW, SMALL, FIRST, SECOND, COPY, sample, regional, refusals
from check import verify_cases

CLEANUP = Path(__file__).with_name("CleanupJoin.cod").read_text()


def existing(text):
    return text.replace('    const ref alias = ', '    ref alias = rows[0].item\n    alias = ')


def joins(seed):
    for outer, expr in [('If', CHOICE), ('Case', SELECT)]:
        for inner, tail in [('If', CHOICE), ('Case', SELECT)]:
            name = outer+inner
            plain = expr.replace('chosen', tail)
            both = expr.replace('spare', 'chosen').replace('chosen', tail)
            early = expr.replace('spare', 'return').replace('chosen', tail)
            for tag, source, flag, expected in [
                ('Single', plain, True, FIRST), ('Both', both, False, SECOND),
                ('Early', early, True, FIRST), ('Small', early, True, FIRST),
                ('Leave', early, False, ''), ('Copy', '('+plain+')', True, COPY),
                ('Field', early.replace('chosen', 'rows[1].item'), True, FIRST),
                ('Slot', expr.replace('spare', 'return').replace('chosen', 'spare = chosen'), True, FIRST),
            ]:
                if tag == 'Slot' and inner == 'Case':
                    continue
                text = sample('C', 'UInt8', source, flag)
                if tag == 'Small':
                    text = text.replace(GROW, SMALL)
                yield name+tag, text, expected, int(not seed and tag not in ('Small', 'Leave'))
            for label, source in [('Simple',expr), ('Nested',plain)]:
                if label == 'Simple' and inner == 'Case':
                    continue
                text = existing(sample('C','UInt8',source))
                yield name+label+'Assign', text, FIRST, int(not seed)
                if seed:
                    for width in (32,64):
                        text = regional(sample('CoD','UInt32',source), width)
                        yield name+label+'Fresh'+str(width), text, FIRST, 1
                        yield name+label+'Assign'+str(width), existing(text), FIRST, 1
            if not seed and outer == 'Case':
                text = sample('C','UInt8',expr.replace('spare','return').replace('chosen','break '+tail))
                yield name+'Break', text, FIRST, 1


def retained(text):
    return (text.replace('const ref alias = ', 'ref dest = rows[0].item\n    const ref alias = dest = ')
            .replace('    spare = ', '    dest = rows[0].item\n    spare = '))


def delivery(seed):
    for tag, expr in [('If', CHOICE), ('Case', SELECT)]:
        text = regional(sample('CoD', 'UInt8', expr), 32) if seed else sample('C', 'UInt8', expr)
        yield tag+'Kept', retained(text), FIRST, 1
        caught = '''try { (rows[7].item:UInt64):void; spare }
        catch (err:const IndexOutOfBoundsError) { chosen }'''
        handler = existing(text.replace(expr, expr.replace('chosen', caught)))
        yield tag+'Catch', 'using "std:exceptions" IndexOutOfBoundsError\n'+handler, FIRST, 1
        # Neither the unreached expression nor the other coordinate may run.
        traced = expr.replace('chosen', CHOICE.replace('chosen', 'rows[pick(1)].item'))
        traced = traced.replace('spare', 'rows[pick(7)].item')
        pick = 'proc pick(i:UInt64) -> UInt64 { behave @print(i); return i }\n'
        yield tag+'Once', text.replace(expr, traced).replace('proc demo', pick+'proc demo'), '1 '+FIRST, 1


def cells(text):
    text = text[:text.index('    ref rows =')] + '''    val start <- 11:UInt64
    val one <- 41:UInt64
    val two <- 73:UInt64
''' + text[text.index('    ref chosen ='):]
    for i, value in enumerate(('start','one','two')):
        text = text.replace(f'rows[{i}]', value)
    return text


def cleanup(seed=False):
    normal = CLEANUP.replace('case flag of {\n        true -> {', 'if (flag) {').replace(
        'try { break chosen }','try { chosen }').replace(
        '        }\n        false -> { spare }\n    }','    } else { spare }')
    for source, client in [('Rows', CLEANUP), ('Words', cells(CLEANUP)),
                           ('RowsTry', normal), ('WordsTry', cells(normal))]:
        if seed and not source.endswith("Try"):
            continue
        for form, text, expected in [
            ('Assign',client,'11 83 59 11 23 73'),
            ('False',client.replace('demo(true)','demo(false)'),'73 11 59 23'),
            ('Cancel',client.replace('behave @print(83:UInt64)','return'),'11'),
            ('Small',client.replace('1048576','2').replace('1048575','1'),'11 83 59 11 23 73'),
            ('Held',client.replace('    alias = ','    const ref held = ').replace(
                '    chosen = ', '    alias = held\n    chosen = '),'11 83 59 11 23 73'),
            ('Fresh',client[:client.index('    ref alias =')]+client[client.index('    alias = '):].replace(
                '    alias = ','    ref alias = ').replace('                behave @print(alias)\n',''),'83 59 11 23 73'),
        ]:
            moves = form not in ("False", "Small") and not (seed and source == "RowsTry")
            yield source+form, text, expected, int(moves)


def lexical_words():
    # The values become addressable before the choice. Moving after
    # receipt isolates the receiving slot from selection-time cleanup.
    program = cells(CLEANUP)
    prefix = program[:program.index('    ref alias =')]
    body = program[program.index('    chosen = start'):]
    for tag, expr in [('If', CHOICE), ('Case', SELECT)]:
        for slot, setup in [('Fresh', 'ref alias = '), ('Assign', 'ref alias = start\n    alias = ')]:
            text = prefix+'    '+setup+expr+'\n    grow(n)\n'+body
            yield 'Cells'+tag+slot,text,'59 11 23 73',1
            yield 'Cells'+tag+slot+'False',text.replace('demo(true)','demo(false)'),'73 11 59 23',1


def formals(seed):
    lexical = Path(__file__).parent.parent/'loan-forwarding'
    sys.path.insert(0,str(lexical))
    from captures import LEXICAL, placements
    grow = '''proc grow(x:UInt64 in O) -> void forall [owner O] {
    const ref growth = make Growth(1048576:UInt64, 7:UInt8) in O
    assert growth[1048575:UInt64] == 7:UInt8
}
'''
    body = LEXICAL[:LEXICAL.index('    output = spare')]+LEXICAL[LEXICAL.index('    output <- 59'):]
    body = body.replace('proc update',grow+'proc update')
    for kind, expr in [
        ('If', 'if (true) { try { spare } finally { grow(saved) } } else { saved }'),
        ('Case', 'case true of { true -> { try { break spare } finally { grow(saved) } }; false -> { saved } }'),
    ]:
        if seed and kind == 'Case':
            continue
        for name, selection in [('Assign', 'output = '+expr),
                                ('Held', 'const ref held = '+expr+'\n    output = held'),
                                ('Result', 'const ref held = output = '+expr)]:
            text = body.replace('    output <- 59', '    '+selection+'\n    output <- 59')
            if name == 'Result':
                text = text.replace('    saved <- 41', '    output = saved\n    saved <- 41').replace(
                    '@print(output)', '@print(held)')
            for tag, source, trace, count in placements('Formal'+kind+name,text, '59 41 41 59'):
                yield tag,source,trace,count
                if name == 'Assign':
                    yield tag+'Small',source.replace('1048576','2').replace('1048575','1'),trace,0


def lifetime():
    for tag, expr in [('If', CHOICE), ('Case', SELECT)]:
        for leaf in ('chosen', 'spare'):
            joined = 'case 5:UInt8 of { val n:UInt8 -> { '+expr.replace(leaf, 'n')+' } }'
            yield tag+'Life'+leaf, sample('C', 'UInt8', joined), 'const ref alias ='


def rejects():
    yield from lifetime()
    for tag, expr in [('If', CHOICE), ('Case', SELECT)]:
        text = sample('C', 'UInt8', expr)
        slot = existing(text)
        yield tag+'Fixed', slot.replace('ref alias = rows[0]', 'const ref alias = rows[0]'), 'alias = '+expr
        yield tag+'Strength', slot.replace('ref spare =', 'ref spare:const UInt8 ='), 'alias = '+expr
        restricted = retained(text).replace('ref dest =', 'ref dest:const UInt8 =')
        yield tag+'ResultReadOnly', restricted, 'alias <- 23'

    for name,text,site in refusals():
        if CHOICE in text:
            yield name,text.replace(CHOICE, SELECT.replace('chosen',CHOICE)),site


if __name__ == '__main__':
    for arg in sys.argv[1:] or ['build/bin/cod-seed','build/bin/cod-booter','build/checked/bin/cod-booter']:
        driver = Path(arg).resolve()
        seed = driver.name == 'cod-seed'
        valid = [*joins(seed), *delivery(seed), *formals(seed), *lexical_words(), *cleanup(seed)]
        verify_cases(driver, valid, rejects())
