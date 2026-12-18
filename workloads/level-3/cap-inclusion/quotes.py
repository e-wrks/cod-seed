"""Generate complete clients from the exact #77 sources, with independent siblings."""
from pathlib import Path
import sys
import shutil

here = Path(__file__).resolve().parent
level = here.parent
sys.path.insert(0,str(level/'bind-passability'))
import clients as bp
from clients import one, later
import verify
from verify import modes

base, final = (bp.work/name/'build/bin/cod-booter' for name in ('base','final'))
installed = (bp.root/'build/bin/cod-booter',bp.root/'build/checked/bin/cod-booter')
quote = (here/'Quote.cod').read_text()
ordinary = (here/'Ordinary.cod').read_text()
rated = (level/'rated-scorer/Rated.cod').read_text()
check = (level/'print-ceiling/Check.cod').read_text()
output = (here/'Output.cod').read_text()
assert output == one(check,'cap Ordinary;','cap Output { using @print }').replace('with Ordinary','with Output')
cap = 'cap Rated { using @print, using @charge }'
select = 'symbol from "./Rate.cod" @adjust as @charge;'
receipt = '    action read:[-> UInt64] with Rated in g = offer;\n'
unit = '    effect @charge <- 1:UInt64;\n'
five = '    effect @rate <- 5:UInt64;\n'
first = '    behave @print(read());\n'
middle = '    {{ effect @rate <- 7:UInt64; behave @print(read()) }};\n'
last = '    behave @print(read())\n'
trace = '19 42 19 48 19 42'
other_trace = '19 46 19 48 19 46'
missing = 'this scalar symbol supply is unproved'
outside = 'the receiver requires a symbol outside the declared cap'


def prepare(tool,label,text):
    path = bp.prepare(tool,label,text)
    if './Rate.cod' in text:
        for name in ('Rate.cod','Other.cod'):
            shutil.copyfile(here/name,path.parent/name)
    return path


verify.prepare = prepare


def other(src):
    return one(src,select,select.replace('Rate.cod','Other.cod'))


def reversed_names(src):
    lines = src.splitlines(True)
    return ''.join(lines[:4][::-1]+lines[4:])


def old(src):
    return one(one(one(src,cap+'\n',''),'-> UInt64 {','-> UInt64 from (@out,@rate) {'),
               'with Rated','from (@print,@charge)')


def history(src):
    return one(src,cap,'cap Rated with (@print,@charge);')


def idle(src):
    return src.split(receipt)[0]+receipt+'    assert true\n}\ndemo();\n'


def until_middle(src):
    return one(one(one(src,unit,''),first,''),last,'')


def covered(src):
    return one(one(src,unit,''),receipt,five+unit+receipt)


def startup(src):
    return f'{len(src.splitlines())}:1',missing


def include(*entries,src=quote,comma=False):
    names = ', '.join('using @'+name for name in entries)
    return one(src,cap,'cap Rated { '+names+(',' if comma else '')+' }')


def quiet(src):
    return one(one(src,'    behave @out(19:UInt64);\n',''),'self.price + @rate','self.price')


def account(src,formal='Rated'):
    twin = 'cap Twin { using @rate, using @out }\n'
    bill = 'proc bill(action price:[-> UInt64] with '+formal+' in G) -> UInt64 ∀[const owner G] { return price() }\n'
    return one(src,'proc demo',twin+bill+'proc demo').replace('behave @print(read())','behave @print(bill(read))')


def sources():
    both = include('print','rate','charge',src=other(quote))
    ready = covered(other(quote))
    yield 'Exact',quote,trace
    yield 'Local',include('out','rate'),trace
    yield 'Reverse',include('charge','print'),trace
    yield 'Comma',include('charge','print',comma=True),trace
    yield 'Repeat',include('out','rate','print','charge','out','rate'),trace
    yield 'Twice',include('charge','charge','print','print'),trace
    yield 'Comments',one(quote,cap,'cap Rated { using @out, # names\n    using\n    @rate, }'),trace
    yield 'ReversedDirectives',reversed_names(quote),trace
    yield 'BothOrigins',covered(both),other_trace
    yield 'Corrected',include('out','rate',src=ready),other_trace
    yield 'OnlyInner',until_middle(quote),'19 48'
    yield 'NoUse',idle(quote),''
    yield 'ColdBoth',idle(both),''
    yield 'WithFormal',account(quote),trace
    yield 'RepeatFormal',account(include('charge','out','print','rate')),trace
    yield 'Constant',quiet(quote),'41 41 41'
    yield 'MovedRead',one(quote,first,first+'    offer.price <- 44:UInt64;\n'),'19 42 19 51 19 45'
    yield 'CapIdentifier',one(quote,'    return self.price + @rate','    val cap <- self.price\n    return cap + @rate'),trace
    yield 'Short',one(quiet(quote),cap,'cap Rated;'),'41 41 41'
    yield 'Empty',include(src=quiet(quote)),'41 41 41'
    yield 'Tight',one(quiet(quote),cap,'cap Rated{}'),'41 41 41'
    yield 'EmptyStandalone',one(idle(quiet(quote)),cap,'cap Rated {}'),''
