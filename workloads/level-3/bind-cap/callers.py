"""Stage the previous library marker and facade. Keep participant inputs byte-for-byte."""
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'bind-loan'))
import loans
from loans import bp,facade,one
from widths import bind as width
pick=loans.proposal
fee,local,late=((here/(file+'Fee.cod')).read_text() for file in ('Ordinary','Local','Later'))
inner='    effect @fee <- 100:UInt64;\n'
outer='    effect @fee <- 3:UInt64;\n'
uncovered=one(fee,inner,'')
head,nominal,relay=bp.spec


def provider(declaration='export cap Ordinary;'):
    return one(one(nominal,'export type Ordinary;',declaration),'] <: Ordinary {','] {')


def use(name,body=None,profile='final',req=head):
    return facade(name,profile,(req,provider() if body is None else body,relay))


def stop(text):
    return text.split('    action exact =')[0]+'    behave @print(7:UInt64)\n}\ndemo();\n'


def peer(text,actual):
    selected='using "./Relay.cod" Ordinary as Also\n'
    return selected+one(text,'with Ordinary in g = '+actual,'with Also in g = '+actual)


def helpers(text):
    src=one(text,'data Large {}','proc cost() -> UInt64 { return @fee }\ndata Large {}')
    return one(src,'return n + @fee','return n + cost()')


def rename(text):
    return one(text,'Ordinary,','Ordinary as Family,').replace('with Ordinary','with Family')


def dual(text,key):
    src=one(text,'Ordinary,','Ordinary, Other,')
    return one(src,'with Ordinary in g = '+key,'with Other in g = '+key)


def twin():
    tool=use('Dual',provider('export cap Ordinary;\nexport cap Other;'))
    file=tool.parents[1]/'lib/cod/monad/__modu__.cod'
    file.write_text(one(file.read_text(),'Ordinary,','Ordinary, Other,'))
    return tool
