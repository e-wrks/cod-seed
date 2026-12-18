"""One selection and two lexical receipts. All variants are complete CoD clients."""
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'bind-passability'))
import clients as bp
from clients import one, later
from verify import verify, argument
from observe import link

ordinary = (here/'Ordinary.cod').read_text()
report = (here/'Report.cod').read_text()
plain = ordinary.replace('where [','∀[')
answer = '5213 5512 5618 5813'
direct_answer = '5213 5512 5518 5713'
selection = next(row for row in report.splitlines() if 'action score:' in row and '= scorer' in row)
formal = next(row for row in report.splitlines() if 'action score:' in row and '= scorer' not in row)
head = 'const owner S, const owner N'
private = 'const owner G, const owner N, const owner S'
error6 = 'operand checking failed (code 6)'


def shared(src):
    src = one(src,'52:UInt8) in s;', '52:UInt8) in t;')
    return one(src,'make Tree in n','make Tree in t')


def narrowed(src):
    return one(one(src,'Parsed[C,D]', 'Parsed[A,B]'),', const owner C, const owner D','')


def local(src):
    src = src[:src.index('proc report(')] + src[src.index('proc exercise('):]
    for x,y in [('a','b'),('b','a')]:
        src = one(src,f'report(score,{x},{y})',f'behave @print(score({x}));\n    behave @print(score({y}))')
    return src


def restricted(src):
    """Narrow just the two agreeing declarations. Preserve report's own promise."""
    src = one(src,'item:const Parsed[S,N]','item:const Parsed[S,S]')
    src = one(src,private,'const owner G, const owner S')
    return one(src,selection,selection.replace('Parsed[S,N]','Parsed[S,S]').replace(head,'const owner S'))


def parent(src):
    return one(one(src,'cap Ordinary;','type Ordinary;'),'Inspect[owner G] {','Inspect[owner G] <: Ordinary {')


def explicit(src, first='A,B', second='C,D'):
    for operand, args in [('first',first),('second',second)]:
        if args:
            src = one(src,f'score({operand})',f'score({operand}) where [{args}]')
    return src


def swapped(src):
    return one(src,formal,formal.replace(head,'const owner N, const owner S'))


def renamed(src):
    src = one(src,private,'const owner G, const owner V, const owner U')
    return one(src,'item:const Parsed[S,N]','item:const Parsed[U,V]')


def reverse(src):
    return one(one(src,'report(score,a,b);','report(score,b,a);'),'report(score,b,a)\n','report(score,a,b)\n')


def only(src):
    return src[:src.index('    scorer.bias')]+ '}\nexercise();\n'


def controls():
    yield 'Plain',ordinary,direct_answer
    yield 'Narrow',narrowed(ordinary),('41:5',error6)
    yield 'NarrowShared',shared(narrowed(ordinary)),direct_answer
    yield 'Proposal',report,('11:5','source read failed (code 7)')


if __name__=='__main__':
    verify('installation',((exe,name,text,expected)
        for exe in (bp.root/'build/bin/cod-booter',bp.root/'build/checked/bin/cod-booter')
        for name,text,expected in controls()))


def second(src, different=False):
    """Select once per receiver. A second method adds 1000 as an entry marker."""
    kind = 'Other' if different else 'Inspect'
    if different:
        body = src[src.index('data Inspect'):src.index('proc report(')]
        src = one(src,'proc report(',body.replace('Inspect','Other').replace(
            'return self.bias','return 1000:UInt64 + self.bias')+'proc report(')
    line = selection.replace('action score:', 'action another:').replace('= scorer;', '= alternate;')
    src = one(src,selection,selection+'\n    const ref alternate = make '+kind+' in g { bias <- 9:UInt64 };\n'+line)
    return one(src,'    report(score,b,a)', '''    report(another,b,a);
    report(score,b,a)''')


def emit(src, supplied=True, partial=False):
    """The reporter chooses the output. The action does no output itself."""
    src = one(src, 'region Arena','proc symbol @out(amount:UInt64) -> void;\nregion Arena')
    src = src.replace('behave @print(score','behave @out(score')
    before = '    report(score,a,b);' if selection in src else '    report(a,b);'
    printer = 'effect @out(amount:UInt64) -> void { behave @print(amount + 1:UInt64) };'
    if not supplied:
        return src
    if partial:
        return one(src,before,'    { '+printer+'\n        '+before.strip()[:-1]+' };')
    return one(src,before,'    '+printer+'\n'+before)


def fee(src, discharge):
    src = one(src,'cap Ordinary;','val symbol @fee:UInt64;\ncap Ordinary;')
    src = one(src,'    return self.bias', ('    effect @fee <- 3:UInt64;\n' if discharge else '')+
              '    return @fee + self.bias')
    return one(src,selection,'    effect @fee <- 9:UInt64;\n'+selection)


def grow(src,bits):
    src = one(src,'region Arena','array Growth[UInt64]:UInt8\nregion Arena')
    src = src.replace('make region {};', f'make region(128:UInt64 -> capacity_hint,{bits}:UInt64 -> ptr_bits) {{}};')
    place = '    scorer.bias <-'
    blocks = ''.join(f'    const ref grow{owner} = make Growth(1048576:UInt64,7:UInt8) in {owner};\n' for owner in 'gsnt')
    return one(src, place, blocks+place)


def mark(src):
    src = one(src,'region Arena','proc "C" mark(n:UInt64) -> UInt64;\nregion Arena')
    src = one(src,'    own region scratch:', '    mark(10:UInt64):void;\n    own region scratch:')
    src = one(src,'defer { (root.past <- 2:UInt64):void }','defer { (root.past <- 2:UInt64):void; mark(11:UInt64):void }')
    src = one(src,'    return self.bias','    mark(20:UInt64):void;\n    return self.bias')
    if '    return 1000:UInt64 +' in src:
        src = one(src,'    return 1000:UInt64 +','    mark(21:UInt64):void;\n    return 1000:UInt64 +')
    if 'proc report(' in src:
        src = one(src,'    behave @print(score(first))','    mark(15:UInt64):void;\n    behave @print(score(first))')
    return one(src,selection,selection+'\n    mark(1:UInt64):void;')


def printer(src, supplied=True, partial=False):
    client = emit(src, supplied, partial)
    method = 'proc @out(amount:UInt64) -> void { behave @print(amount + 1:UInt64) }'
    return one(client,'region Arena',method+'\nregion Arena').replace('effect @out(amount:UInt64) -> void { behave @print(amount + 1:UInt64) };','effect proc @out;')


def decorate(src,supplied=True,partial=False):
    body = emit(src,supplied,partial).replace('proc symbol @out(amount:UInt64) -> void;', 'symbol @out:proc(UInt64) -> UInt64;')
    body = body.replace('effect @out(amount:UInt64) -> void { behave @print(amount + 1:UInt64) };',
                        'effect @out(amount:UInt64) -> UInt64 { return amount + 1:UInt64 };')
    for arg in ('first','second'):
        body = one(body,f'behave @out(score({arg}))',f'behave @print(behave @out(score({arg})))')
    return body


def margin(src,install=True,short=False):
    body=one(src,'region Arena','val symbol @extra:UInt64;\nregion Arena')
    for arg in ('first','second'):
        body=one(body,f'@print(score({arg}))',f'@print(score({arg}) + @extra)')
    before = '    report(score,a,b);' if selection in src else '    report(a,b);'
    if install:
        effect = 'effect @extra <- 1:UInt64;'
        scope = '    { '+effect+'\n        '+before.strip()[:-1]+' };' if short else '    '+effect+'\n'+before
        return one(body,before,scope)
    return body


def expired(src):
    return margin(src,True,True).replace('{ effect @extra','{{ effect @extra').replace('a,b) };','a,b) }};')


def shadow(src):
    return one(expired(src),'    {{ effect @extra','    effect @extra <- 9:UInt64;\n    {{ effect @extra')


def mismatch(src):
    src = one(src,'cap Ordinary;', 'cap Ordinary;\ncap Different;')
    return one(src,selection,selection.replace('Ordinary','Different'))


def silent(src):
    return one(src,'using symbol "std:io" @print;', '').replace(
        'behave @print(score(first))','score(first):void').replace(
        'behave @print(score(second))','score(second):void')


def first_wrong(src):
    return explicit(src,'C,D','C,D')


def last_wrong(src):
    return explicit(src,'A,B','A,B')


def alternate_owner(src):
    """A second actual G for another entry of the same reporter."""
    return second(src).replace('    const ref alternate = make Inspect in g',
        '    own region h:Arena <- make region {};\n    const ref alternate = make Inspect in h').replace(
        'with Ordinary in g = alternate', 'with Ordinary in h = alternate')


def only_second(src):
    return one(src,'    report(score,a,b);\n','')


def captured(src):
    return one(src,'    return self.bias','    behave @print(19:UInt64);\n    return self.bias')


def unselected(src):
    return one(src,'using symbol "std:io" @print;','')


def repeated(src):
    return src.replace('    report(score,a,b);','    report(score,a,a);').replace(
        '    report(score,b,a)','    report(score,b,b)')


def private_actual(src):
    return one(src,selection,selection.replace('S,N','Left,Right').replace(
        head,'const owner Right, const owner Left'))


def renamed_formal(src):
    return one(src,formal,formal.replace('S,N','Bytes,Nodes').replace(
        head,'const owner Nodes, const owner Bytes'))


def others(src):
    return one(src, '    report(score,a,b);','    report(score,a,b) where [g,t,t,s,n];').replace(
        '    report(score,b,a)\n','    report(score,b,a) where [g,s,n,t,t]\n')


def written(src):
    return one(others(src), 'where [g,t,t,s,n]','where [s,t,t,s,n]')
