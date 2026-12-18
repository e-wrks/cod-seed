"""Expose the two #77 clients, the independent copy and the relay schedules."""
from pathlib import Path
from itertools import product
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'cap-admission'))
import clients as admission
from clients import one, v, stops

quote=(here/'Quote.cod').read_text()
earlier=(here/'Earlier.cod').read_text()
test='    action test:[-> UInt64] with Ordinary in g = sample;\n'
preview='    action preview = keep(test);\n'
show='    behave @print(preview());\n'
factor='    effect @factor <- 10:UInt64;\n'
bills='    behave @print(bill(quoted));\n    behave @print(bill(live))\n'
changed='    sample.price = other.price;\n'
raised='    r.n <- 119:UInt64;\n'
saved='    action quoted = keep(keep(price));\n'
item='    action live = keep(sample.price);\n'
typed=':[-> UInt64] with Pricing in g'
binders='∀[cap M, const owner G]'
concrete=one(quote.replace('with M in G','with Pricing in G'),binders,'∀[const owner G]')
concrete=one(concrete,preview+show,'    behave @print(test());\n')
local=concrete[:concrete.index('proc keep')]+concrete[concrete.index('proc demo'):]
local=one(one(local,'keep(keep(price))','price'),'keep(sample.price)','sample.price')
expected=[150,1190,750]
after=[150,750,750]
end='}\ndemo();\n'
def move(src,chunk,point,before=True):
    return one(one(src,chunk,''),point,chunk+point if before else point+chunk)


def read(src,field,late):
    if late:
        body=next(line+'\n' for line in src.splitlines() if line.startswith('    action quoted'))
        src=move(src,body,changed,False)
    if field:
        body=next(line for line in src.splitlines() if line.startswith('    action quoted'))
        src=one(src,body,body.replace('price','sample.price'))
    return src


def order(src,first):
    return move(src,test+preview,saved) if first else src


def relay(src,depth,price='',ordinary=''):
    def call(operand,clause):
        for i in range(depth):
            operand='keep('+operand+')'+clause
        return operand
    key='sample.price' if 'keep(keep(sample.price))' in src else 'price'
    src=one(src,'quoted = keep(keep('+key+'))','quoted = '+call(key,price))
    src=one(src,'live = keep(sample.price)','live = '+call('sample.price',price))
    return one(src,'preview = keep(test)','preview = '+call('test',ordinary))


def growth(src,width):
    src=one(src,'region Shop','array Growth[UInt64]:UInt8\nregion Shop')
    src=one(src,'make region {}',f'make region({width}:UInt64 -> ptr_bits) {{}}')
    return one(src,raised,'    const ref pad = make Growth(1048576:UInt64,7:UInt8) in g;\n'+raised)


def omit(src,which,expired):
    src=one(src,bills,f'    behave @print(bill({which}))\n')
    if expired: return one(src,factor,'    {{\n'+factor+'    }};\n')
    return one(src,factor,'')


def explicit(mode):
    if mode=='Infer': return '',''
    fields={'Both':'{},g','Cap':'{}','Owner':'g -> G','Label':'{} -> M','Reverse':'g -> G,{} -> M'}
    return tuple(' where ['+fields[mode].format(name)+']' for name in ('Pricing','Ordinary'))


def alternate(src):
    text=one(src,'cap Ordinary;','cap Ordinary;\ncap Retail with (@factor);')
    text=one(text,'price:[-> UInt64] with Pricing in g = r','price:[-> UInt64] with Retail in g = r')
    # Keep the sample's field and its original presentation independent.
    text=one(text,'action price:[-> UInt64] with Retail in g = r',
             'action sale:[-> UInt64] with Retail in g = r\n    action price:[-> UInt64] with Pricing in g = r')
    text=one(text,'keep(keep(price))','keep(keep(sale))')
    body=text[text.index('proc bill'):text.index('proc keep')]
    return one(text,'proc keep',body.replace('Pricing','Retail').replace('bill','charge')+'proc keep')


def foreign(src):
    return one(src,'g:Shop <- make region {}','g:Shop <- make region {};\n    own region h:Shop <- make region {}')


def bare(src):
    return one(src,'self.n * @factor','self.n')


def rebill(src):
    return one(src,factor+bills,'''    {{
        effect @factor <- 3:UInt64;
        behave @print(bill(live))
    }};
    effect @factor <- 7:UInt64;
    behave @print(bill(quoted))
''')


def restore(src,selected='quoted'):
    view=show if show in src else '    behave @print(test());\n'
    return one(src,view,view+f'    sample.price = {selected};\n'+view)


def family(src):
    return one(one(src,'action p:[-> UInt64] from (@factor)','action p:[-> UInt64] from F'),
               'from (@factor) in G where [const owner G]','from F in G where [F,const owner G]')


def historical():
    for profile in ('first','checked'):
        yield profile,'Quote',quote,('4:5',admission.read)
        yield profile,'Earlier',earlier,expected
        yield profile,'One',one(earlier,'keep(keep(price))','keep(price)'),expected
        yield profile,'Local',one(earlier,'keep(keep(price))','price'),('29:5',v.wrong)
        written='quoted:[-> UInt64] from (@factor) in g = price'
        yield profile,'TypedLocal',one(earlier,'quoted = keep(keep(price))',written),('29:5',v.wrong)
        yield profile,'Effect',family(earlier),('29:26',v.limit)
        yield profile,'Preview',earlier.split(factor)[0]+end,[150]
        yield profile,'NoCustomer',one(earlier,factor,'\n'),None
        yield profile,'Restore',restore(earlier),[150,238,1190,750]
        yield profile,'Rebill',rebill(earlier),[150,225,833]
        yield profile,'LocalWrite',restore(earlier,'price'),('35:5',v.wrong)
        for field,late in product((False,True),repeat=2):
            yield profile,f'Read{int(field)}{int(late)}',read(earlier,field,late),after if late and field else expected
        for which,expired in product(('live','quoted'),(False,True)):
            yield profile,which+str(expired),omit(earlier,which,expired),None
    yield 'reference','Generic',quote,('20:46','source read failed (code 24)')
    yield 'reference','Unmarked',one(quote,'cap M,','M,'),expected


def copies(profile):
    for field,late,written in product((False,True),repeat=3):
        name=f'Copy{int(field)}{int(late)}{int(written)}'
        text=read(local,field,late)
        if written:
            text=one(text,'quoted =','quoted'+typed+' =')
        want=after if field and late else expected
        if profile=='reference' and not field:
            want=('28:5' if late else '27:5',v.wrong if written else v.limit)
        yield profile,name,text,want
    for depth,field,late in product((1,2),(False,True),(False,True)):
        text=concrete if depth==2 else one(concrete,'keep(keep(price))','keep(price)')
        name=f'Fixed{depth}{int(field)}{int(late)}'
        yield profile,name,read(text,field,late),after if field and late else expected


def relays():
    for first,depth,field,late in product((False,True),(1,2),(False,True),(False,True)):
        src=read(order(quote,first),field,late)
        for spelling in ('Infer','Both','Cap','Owner','Label','Reverse'):
            label=f'{spelling}{int(first)}{depth}{int(field)}{int(late)}'
            yield label,relay(src,depth,*explicit(spelling)),after if field and late else expected


def cold(src):
    return src.split(show)[0]+end


def presentation():
    for i,src in enumerate([quote,bare(quote),order(quote,True),order(bare(quote),True)]):
        total=[75,119,75] if i%2 else expected
        yield f'Full{i}',src,total
        yield f'Cold{i}',cold(src),[]
        yield f'Preview{i}',src.split(factor)[0]+end,total[:1]
        for which,expired in product(('live','quoted'),(False,True)):
            yield f'Need{i}{which}{int(expired)}',omit(src,which,expired),None
    yield 'SameReceiver',one(bare(quote),show,
        '    action simple:[-> UInt64] with Ordinary in g = r;\n'
        '    action direct = keep(keep(simple));\n    behave @print(direct());\n'+show),[119,75,119,75]
    yield 'Rebill',rebill(quote),[150,225,833]
    yield 'Restore',restore(quote),[150,238,1190,750]
    yield 'WrittenResult',one(quote,'quoted =','quoted'+typed+' ='),expected
    yield 'Retail',one(alternate(quote),'bill(quoted)','charge(quoted)'),expected
    yield 'RetailActual',one(one(alternate(quote),'bill(quoted)','charge(quoted)'),
                            'keep(sale)','keep(sale) where [Retail,g]'),expected
    yield 'ReversedRoles',one(quote,binders,'∀[const owner G, cap M]').replace(
        'keep(price)','keep(price) where [g,Pricing]').replace('keep(test)','keep(test) where [g,Ordinary]'),expected
    yield 'Renamed',one(quote,binders,'forall [cap K, const owner G]').replace(
        'with M in G','with K in G').replace('keep(price)','keep(price) where [Pricing -> K]'),expected
    yield 'Word',quote.replace('∀[','forall ['),expected
    for width in (32,64):
        yield 'Moved'+str(width),growth(quote,width),expected
        yield 'MovedField'+str(width),growth(read(quote,True,False),width),expected


def rejection():
    stop=quote.split(changed)[0]+end
    name='keep(price)'
    for label,clause in [('Other','Ordinary'),('Type','UInt64'),('Flip','g,Pricing'),
                         ('Private','Pricing -> K'),('Duplicate','Pricing -> M,Pricing -> M'),
                         ('Owner','h -> G'),('Both','Pricing,h'),('Kind','Pricing -> G')]:
        wrong_owner='h' in clause
        text=foreign(stop) if wrong_owner else stop
        reason=v.wrong
        if label in ('Private','Duplicate'): reason='operand checking failed (code 9)'
        if wrong_owner: reason=v.owner
        if label=='Kind': reason='operand checking failed (code 5)'
        text=one(text,name,name+' where ['+clause+']')
        site='32:26' if wrong_owner else '31:26'
        yield 'Explicit'+label,text,(site,reason)
        yield 'Later'+label,text+'func later() -> UInt64 { return (2:Int64) }\n',(site,reason)
    for i,src in enumerate((local,read(local,True,False),stop)):
        line=27 if i<2 else 31
        text=src.split(changed)[0]+end if i<2 else src
        yield 'WrongCap'+str(i),one(text,'quoted =','quoted'+typed.replace('Pricing','Ordinary')+' ='),(f'{line}:5',v.wrong)
        yield 'WrongOwner'+str(i),one(foreign(text),'quoted =','quoted'+typed[:-1]+'h ='),(f'{line+1}:5',v.owner)
    yield 'DistinctFormal',alternate(quote),('44:19',v.wrong)
    yield 'DistinctActual',one(alternate(quote),'keep(sale)','keep(sale) where [Pricing]'),('36:26',v.wrong)
    yield 'DistinctResult',one(alternate(quote),'quoted =','quoted'+typed+' ='),('36:5',v.wrong)
    yield 'ReturnMismatch',one(quote,'with M in G ∀','with Pricing in G ∀'),('21:5',v.wrong)
    yield 'MissingBinder',one(quote,'cap M, ',''),('20:31','name binding failed (code 1)')
    yield 'Unmarked',one(quote,'cap M,','M,'),('31:26',v.wrong)
    yield 'InvokeUnknown',one(quote,'    return p\n','    p():void; return p\n'),('21:5',v.limit)


def mark(src):
    return one(src,'    return p\n','    behave @print(88:UInt64);\n    return p\n')


def priced_only():
    return one(quote,preview+show,'    behave @print(test());\n')


def two_bodies():
    helper=concrete[concrete.index('proc keep'):concrete.index('proc demo')]
    start=quote[:quote.index('proc keep')]
    client=quote[quote.index('proc demo'):]
    return start+helper+helper.replace('keep','passOn').replace('Pricing','Ordinary')+one(client,'keep(test)','passOn(test)')


def extra():
    yield 'KeepTrace',mark(quote),[88]*4+expected
    yield 'ColdTrace',cold(mark(quote)),[88]*4
    yield 'TraceDouble',mark(relay(quote,2)),[88]*6+expected
    yield 'TwoConcrete',two_bodies(),expected
    yield 'OneCapActual',priced_only(),expected
    yield 'FieldRestore',restore(read(quote,True,False)),[150,238,1190,750]
    yield 'CallOnly',one(cold(quote),preview,preview+'    behave @print(preview())\n'),[150]
    yield 'LocalTwice',one(local,'    action quoted = price;','    action stored = price;\n    action quoted = stored;'),expected
    yield 'BillSavedBare',one(bare(quote),show,''),[119,75]
    yield 'LocalDirect',one(quote,bills,'    behave @print(quoted());\n    behave @print(live())\n'),expected
    yield 'DirectMissing',one(one(bare(quote),factor,''),bills,'    behave @print(quoted())\n'),None


def boundaries():
    yield 'Retain',one(quote,item,'    action live = keep(quoted);\n'),[150,1190,1190]
    yield 'LocalThenKeep',one(quote,saved,'    action copy = price;\n'+saved.replace('price','copy')),expected
    yield 'ViaLocal',one(quote,'    return p\n','    action q = p; return q\n'),expected
    yield 'NewPrice',one(quote,changed,changed+'    replacement.n <- 54:UInt64;\n'),[108,1190,540]
    yield 'MissingAtCopyCall',one(one(bare(local),factor,''),bills,'    behave @print(quoted())\n'),None
    yield 'MissingAtFieldCall',one(one(bare(quote),factor,''),bills,'    behave @print(live())\n'),None

    # Distinguish an immediate effect of the helper from its argument's ceiling.
    reads=one(quote,'    return p\n','    behave @print(@factor); return p\n')
    yield 'Immediate',cold(reads),None
    yield 'ImmediateSupplied',one(reads,saved,'    effect @factor <- 6:UInt64;\n'+saved),[6]*4+expected

    # Each selection still has one owner. A new call can choose another.
    remote=('    const ref remote = make Scale in h { n <- 59:UInt64 }\n'
            '    action distant:[-> UInt64] with Pricing in h = remote;\n'
            '    action third = keep(keep(distant)) where [Pricing,h];\n')
    split=one(foreign(quote),item,item+remote)
    split=one(split,bills,bills.rstrip()+';\n    behave @print(bill(third))\n')
    yield 'SecondStore',split,[*expected,590]
    yield 'CrossedStore',one(split,'[Pricing,h]','[Pricing,g]'),('38:20',v.owner)
    yield 'WrongField',one(alternate(quote),changed,'    sample.price = quoted;\n'),('37:5',v.wrong)
    yield 'WrongBody',one(quote.split('proc demo')[0],'with M in G ∀','with Ordinary in G ∀'),('21:5',v.wrong)
    yield 'MissingCap',one(quote.split(changed)[0]+end,'keep(price)','keep(r)'),('31:26',v.wrong)
    yield 'PriceWrite',restore(quote,'price'),('38:5',v.wrong)
    yield 'ExtraCap',one(quote,'cap M,','cap M, cap X,'),('20:49',v.limit)
    wrapper=('proc relay(action p:[-> UInt64] with K in G)\n'
             '    -> action[-> UInt64] with K in G ∀[cap K, const owner G] { return keep(p) }\n')
    relay_call=one(quote,'proc demo',wrapper+'proc demo')
    yield 'AbstractActual',one(relay_call,'keep(keep(price))','relay(price)'),('24:73',v.wrong)
