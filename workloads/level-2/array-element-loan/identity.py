"""Reference identity retains an owner and a selection through right-side effects."""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
HEADER = '''default UInt64
using symbol "std:io" @print
'''
START = HEADER + '''array Growth[UInt64]:UInt8
proc demo() -> void {
    val a <- 17:UInt64
'''
END = '\n}\ndemo();\n'
REGION = (HERE / 'RegionalField.cod').read_text().split('    const ref old')[0]
PLAN = '''data Other { x:UInt64 }
proc unused(a:const Other in O) -> void forall[const owner O] {}
'''


def test(condition):
    return 'if (' + condition + ') { behave @print(41:UInt64) } else { behave @print(91:UInt64) }'


def fixed():
    conditions = ['p is null', 'p is null in here', 'null in here is p', 'p is p', 'p is q']
    clear = HEADER + '''proc demo() -> void {
    val a <- 17:UInt64
    ptr p:UInt64 in here = a; (p = null):void;
    ptr q:UInt64 = null in here
    ''' + ';\n    '.join(map(test, conditions)) + END
    for name, source in [('Clear', clear), ('Initial', clear.replace('a; (p = null):void;', 'null;'))]:
        yield name, source, '41 41 41 41 41'
        yield name+'Plan', source+PLAN, '41 41 41 41 41'
    yield 'QualifiedNulls', HEADER+'proc demo() -> void { '+ '; '.join(map(test, [
        'null in here is null in here', 'null is null in here', 'null in here is null']))+END, '41 41 41'
    yield 'Bare', HEADER+'proc demo() -> void { ptr p:UInt64 = null in here; '+test('p is null')+END, '41'
    pair = START + '    ref p = a; val b <- 17:UInt64; const ref q = b; '
    yield 'Groups', pair + '; '.join(map(test, ['p is { p }', 'p is q', '{ p } is { p }'])) + END, '41 91 41'
    yield 'Branch', pair + test('p is if (true) { p } else { q }')+END, '41'
    yield 'LeftBranch', pair + test('if (false) { q } else { p } is p')+END, '41'
    yield 'Finally', pair + test('p is try { p } finally { (p = b):void }')+'; '+test('p is q')+END, '41 41'
    yield 'Order', pair + test('{ behave @print(61:UInt64); p } is { behave @print(71:UInt64); q }') + END, '61 71 91'
    yield 'Delayed', pair + 'defer { '+test('p is q')+' }; p = b; behave @print(71:UInt64)' + END, '71 41'
    yield 'Discard', pair + '({ behave @print(61:UInt64); p } is { behave @print(71:UInt64); p }):void' + END, '61 71'
    owners = HEADER+'''region Store {}
proc same(ptr p:const UInt64 in L, ptr q:const UInt64 in R) -> void forall[const owner L, const owner R] {
    TEST
}
proc demo() -> void {
    own region r:Store <- make region {}
    own region s:Store <- make region {}
    ptr a:UInt64 in r = null
    ptr b:UInt64 in s = null
    same(a,a)
    same(a,b)
''' + END
    for label, condition in [('Formal', 'p is q'), ('Qualified', 'p is null in R')]:
        for prefix, body in [('',test(condition)), ('Deferred','defer { '+test(condition)+' }'),
                             ('Callback','invoke() { '+test(condition)+' }')]:
            source = owners.replace('TEST',body)
            if prefix == 'Callback':
                source = source.replace('proc same','proc invoke(here body() -> void) -> void { body() }\nproc same')
            yield prefix+label, source, '41 91'


def across(label, start, regional, size):
    grow = f'''behave @print(71:UInt64); const ref more = make Growth({size}:UInt64, 7:UInt8)''' + (
        ' in r' if regional else '') + f'; assert more[{size-1}:UInt64] == 7:UInt8; '
    saved = start
    start = start.split('ptr kept:')[0]
    left = 'p' if regional else '{ p }'
    for rel, suffix, result in [('is', 'Live','41'), ('is not','Not','91')]:
        yield label+suffix, start+test(left+' '+rel+' { '+grow+'p }')+END, '71 '+result
    yield label+'Saved', saved+grow+test('kept is p')+END, '71 41'
    if regional:
        for tail, result in [('kept','41'), ('p','91')]:
            yield label+'Rebind'+tail, saved+test('p is { '+grow+'p = rows[2].item; '+tail+' }')+END, '71 '+result
        yield label+'Other', start+test('p is { '+grow+'rows[2].item }')+END, '71 91'


def moving(size):
    for form in ['ref', 'ptr']:
        decl = 'ptr p:UInt64' if form == 'ptr' else 'ref p'
        start = START+'    '+decl+' = a; ptr kept:UInt64 = p; '
        yield from across(form, start, False, size)
    for layout in ['CoD','C']:
        for width in (32,64):
            start = REGION.replace('32 -> ptr_bits',f'{width} -> ptr_bits')
            if layout == 'C':
                start = start.replace('data Cell', 'data "C" Cell')
            start += '    ptr p:UInt32 in r = rows[1].item; ptr kept:UInt32 in r = p; '
            yield from across(layout+str(width), start, True, size)

def consumers():
    call = HEADER + '''proc same(p:const UInt64 in L, q:const UInt64 in R) -> void forall[const owner L, const owner R] {
    TEST
}
proc outer(a:const UInt64 in A) -> void forall[const owner A] {
    val b <- 17:UInt64
    same(a,b)
}
proc demo() -> void {
    val a <- 17:UInt64
    val b <- 17:UInt64
    same(a,a)
    same(a,b)
    outer(a)
''' + END
    for name, phrase in [('Inputs', test('p is q')), ('InputsDeferred', 'defer { '+test('p is q')+' }'),
                         ('InputsHere', 'invoke() { '+test('p is q')+' }'),
                         ('InputsInstalled', '''effect proc @quote() -> UInt64 {
        if (p is q) { return 41:UInt64 }
        return 91:UInt64
    };
    behave @print(behave @quote())''')]:
        headers = {'InputsHere':'proc invoke(here body() -> void) -> void { body() }\n',
                   'InputsInstalled':'proc symbol @quote() -> UInt64;\n'}
        yield name, call.replace('proc same',headers.get(name,'')+'proc same').replace('TEST',phrase), '41 91 91'
    absent = HEADER+'''region Store {}
proc demo() -> void {
    own region r:Store <- make region {}
    own region s:Store <- make region {}
    ptr p:UInt64 in r = null
    ptr q:UInt64 in s = null
    '''
    yield 'Different', absent + test('p is { behave @print(71:UInt64); q }') + END, '71 91'
    yield 'DifferentNot', absent + test('p is not null in s') + END, '41'
    yield 'Presence', 'using "std:exceptions" NullPointerException\n' + absent + '''try {
        if (p is not null in s) { behave @print(p) }
    } catch (e:const NullPointerException) { behave @print(73:UInt64) }''' + END, '73'
    left = START+'    ref p = a; val b <- 19:UInt64; const ref kept = p; '
    yield 'SelectLeft', left + test('p is { p = b; kept }') + END, '41'
    yield 'SelectRight', left + test('p is { p = b; p }') + END, '91'
    yield 'ClearAfterLeft', START+'    ptr p:UInt64 = a; '+test('p is { p = null; p }') + END, '91'
    yield 'Access', START+'    ref p = a; const ref q:const UInt64 = a; '+test('p is q')+END, '41'
    yield 'After', START+'    ptr p:UInt64 = a; defer { '+test('p is null')+' }; (p = null):void; behave @print(71:UInt64)'+END, '71 41'
    yield 'Exit', START+'    ref p = a; defer { behave @print(73:UInt64) }; '+test(
        '{ behave @print(71:UInt64); return } is { behave @print(81:UInt64); p }')+END, '71 73'
    yield 'RightExit', START+'    ref p = a; defer { behave @print(73:UInt64) }; '+test(
        '{ behave @print(71:UInt64); p } is { behave @print(81:UInt64); return }')+END, '71 81 73'
    yield 'Bounds', 'using "std:exceptions" IndexOutOfBoundsError\n'+REGION+'''    ptr p:UInt32 in r = rows[1].item
    try {
        '''+test('{ behave @print(71:UInt64); p } is { behave @print(73:UInt64); rows[3].item }')+'''
    } catch (err:const IndexOutOfBoundsError) { behave @print(81:UInt64) }'''+END, '71 73 81'

def restrictions():
    local = HEADER+'proc demo() -> void { val a <- 17:UInt64; ref p = a; '
    for label, condition in [('Independent', 'p is 17:UInt64'), ('Values', '17:UInt64 is 17:UInt64'),
                             ('Unowned','null is null'), ('Read','p is (p)')]:
        yield label, local+test(condition)+END
    yield 'ReadOnly', local+'const ref q:const UInt64 = a; if (p is q) { (q <- 71:UInt64):void }'+END


def clients(seed):
    for name, text, expected in [*fixed(), *consumers()]:
        # The trusted translator limits captures of pointer formals and installed procedures.
        if seed and name in ('CallbackFormal', 'CallbackQualified', 'InputsInstalled'):
            continue
        yield name, text, expected, 0
    for size, suffix, moves in [(8, 'Small', 0), (1048576, 'Moving', 1)]:
        for name, text, expected in moving(size):
            yield name+suffix, text, expected, moves


if __name__ == '__main__':
    from check import verify_cases

    for tool in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        driver = Path(tool).resolve()
        refused = [(name, text, 'if (') for name, text in restrictions()]
        verify_cases(driver, clients(driver.name == 'cod-seed'), refused, link_object=True)
