"""The 1259b0c join and draft Checkout from #77 with controlled source edits."""
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'nested-caps'))
from catalog import v,one,site,stops,tier,units,edit,write,moved,end,later

v.tools['final']=v.work/'final/build/bin/cod-booter'
join=(here/'Join.cod').read_text()
draft=(here/'Checkout.cod').read_text()
answers=[230,238,150,225,357]
reverse=[150,150,150,225,225]
copied=[230,150,150,225,225]
markers=[1,10,10,115,230,119,238,10,75,150,10,75,225,119,357]
invoice='cap Invoice with (@tier, @units);'
old_live='    action live:[-> UInt64] from (@tier, @units) in g = join(list);\n'
live='    action live:[-> UInt64] with Invoice in g = work;\n'
make='    const ref work = make Checkout in g { offers = list };\n'
select='    action chosen = selectRate(self.offers);\n'
field='    action offers:[-> action[-> UInt64] with Price in G] with SelectRate in G,'
decl='val symbol @audit:UInt64;\n'
audit='    effect @audit <- 7:UInt64;\n'
charge='''proc charge(action bill:[-> UInt64] from (@tier, @units, @audit) in G) -> UInt64 where [const owner G] {
    return bill()
}
'''
two='(@tier, @units)'
three='(@tier, @units, @audit)'
nested='''data Checkout[owner G] {
    action offers:[-> action[-> UInt64] from (@units) in G] from (@tier) in G,
}
proc (const Checkout in G).(())() -> UInt64 from (@tier, @units) where [const owner G] {
    action chosen = self.offers();
    return order(chosen)
}
'''
known='''data Checkout[owner G] {
    ref offers:const Offers,
}
proc (const Checkout in G).(())() -> UInt64 from (@tier, @units) where [const owner G] {
    if (@tier == 0:UInt64) { return order(self.offers.standard) }
    return order(self.offers.special)
}
'''
earlier=one(join,'proc demo',nested+'proc demo')
earlier=one(earlier,old_live,make+old_live.replace('join(list)','work'))
concrete=one(one(earlier,nested,known),make,make.replace('= list','= r'))


def until(src,tail):
    assert tier in src
    return src.rsplit(tier,1)[0]+tail+end


def output(expr):
    return '    behave @print('+expr+')\n'


def policy(src):
    return one(src,'== 0:UInt64) { return self.standard','== 1:UInt64) { return self.standard')


def marked(src):
    if 'ReadTier' in src:
        src=one(src,'return @tier','behave @print(10:UInt64); return @tier')
    else:
        src=one(src,'    if (@tier','    behave @print(10:UInt64);\n    if (@tier')
    return one(one(src,'return self.price','behave @print(self.price); return self.price'),
               tier,'    behave @print(1:UInt64);\n'+tier).replace('(@tier)','(@tier,@print)').replace(
                   '(@units)','(@units,@print)').replace(two,'(@tier, @units, @print)')


def timing(src,expr):
    yield 'Original',src,answers
    yield 'Reverse',policy(src),copied if src==concrete else reverse
    yield 'TierChange',one(one(src,write,''),units,units+tier.replace('0:','1:')),[150,238,150,225,357]
    yield 'NoWrite',one(src,write,''),[230,238,238,357,357]
    yield 'Before',one(one(src,write,''),tier,write+tier),[150,150,150,225,225]
    yield 'MissingTier',until(src,units+output(expr)),None
    yield 'MissingUnits',until(src,tier+output(expr)),None
    for name,supply in [('Tier',tier),('Units',units)]:
        block='    {{\n'+supply+'    }};\n'
        yield 'Expired'+name,until(src,block+(units if name=='Tier' else tier)+output(expr)),None
    for width in (32,64):
        yield 'Move'+str(width),moved(src,width),answers


def traced(src):
    text=marked(src)
    yield 'Marked',text,markers
    yield 'Assembly',until(text,''),[1]
    yield 'Saved',text.split(units)[0]+end,[1,10]
    yield 'FirstLive',text.split(write)[0]+end,markers[:5]
    yield 'OneLive',until(text,tier+units+output('live()')),[1,10,115,230]


def old_controls():
    yield from timing(join,'live()')
    yield from traced(join)
    for label,text,want in timing(concrete,'live()'):
        yield 'Copy'+label,text,want
    yield 'Draft',draft,('5:5','source read failed (code 25)')
    yield 'Inferred',one(join,old_live,'    action live = join(list);\n'),answers
    yield 'Both',one(join,'proc demo',charge.replace(three,two)+'proc demo').replace('live()','charge(live)'),answers
    yield 'Field',earlier.split('proc (const Checkout')[0]+'behave @print(7:UInt64);\n',[7]
    yield 'FieldDirect',earlier,('28:21',v.limit)
    yield 'FieldLocal',one(earlier,'action chosen = self.offers();','action current = self.offers(); action chosen = current();'),('28:22',v.limit)
    for key in ('tier','units'):
        binding=old_live.replace(two,'(@'+key+')')
        yield 'ListNarrow'+key,one(until(join,''),old_live,tier+units+binding),('35:5',v.wrong)
    wide=one(one(join,'region Shop',decl+'region Shop'),old_live,old_live.replace(two,three))
    yield 'WideDirect',until(wide,tier+units+output('live()')),[230]
    named=one(wide,'    action live:', '    const ref both = join(list);\n    action live:').replace('in g = join(list)','in g = both')
    yield 'WideNamed',until(named,tier+units+output('live()')),[230]
    relay=one(wide,'proc demo',charge+'proc demo')
    yield 'WideFormal',until(relay,tier+units+output('charge(live)')),None
    yield 'WideSupplied',until(relay,tier+units+audit+output('charge(live)')),[230]
    read=wide.replace('(@units)','(@units, @audit)').replace('self.price * @units','self.price * @units + @audit')
    yield 'ReadsMissing',until(read,tier+units+output('live()')),None
    yield 'ReadsSupplied',until(read,tier+units+audit+output('live()')),[237]
    yield 'CopyList',until(wide,tier+units+audit+'    action again:[-> UInt64] from '+three+' in g = live;\n'+output('again()')),('38:5',v.wrong)
    slot='data Slot[owner G] { action receipt:[-> UInt64] from '+three+' in G, }\n'
    yield 'FieldList',until(one(wide,'proc demo',slot+'proc demo'),tier+units+audit+
                         '    const ref box = make Slot in g { receipt = live };\n'+output('box.receipt()')),('39:21',v.wrong)


def line_after(text,first,second):
    return text[:text.index(first)]+text[text.index(second):]


def isolate():
    fixed='cap SelectRate;\ncap Price;\n'+draft[draft.index('proc selectRate'):draft.index('proc order')]
    for outer,inner in [(False,False),(False,True),(True,False),(True,True)]:
        src=fixed
        if outer:
            src=src.replace('with M in','with SelectRate in').replace('cap M, ','')
        if inner:
            src=src.replace('with N in','with Price in').replace('cap N, ','')
        yield 'Formal'+str(int(outer))+str(int(inner)),src,('3:17',v.limit) if outer or inner else []
    declaration=line_after(draft,'proc (const Checkout','proc demo')
    short=declaration.split('proc demo')[0]
    yield 'Declaration',short+'behave @print(7:UInt64);\n',[7]
    yield 'BuildOnly',declaration.split(live)[0]+end,[]
    yield 'Read',declaration.split(live)[0]+'    action current = work.offers;\n'+end,[]
    yield 'Argument',until(declaration.replace(live,''),tier+'    action chosen = selectRate(work.offers);\n'),[]
    # Separate checking the method from constructing a Checkout.
    for expr,label in [('selectRate(self.offers)','Generic'),('self.offers()','Direct'),
                       ('selectRate(current)','Local')]:
        code=one(draft,select,('    action current = self.offers;\n' if label=='Local' else '')+
                 f'    action chosen = {expr};\n')
        yield 'Only'+label,code.split('proc demo')[0],[]
        yield 'Full'+label,code,answers
    yield 'CopyPolicy',private_copy(),answers


def private_copy():
    policy='''    if (@tier == 0:UInt64) { return order(self.offers.standard) }
    return order(self.offers.special)'''
    src=one(one(draft,field,'    ref offers:const Offers,'),make,make.replace('= list','= r'))
    return one(src,select+'    return order(chosen)',policy)


def invoice_controls():
    # Cover both the method and the public ceiling on a cold presentation.
    for expr in ('live()','order(live)'):
        tag='Direct' if expr=='live()' else 'Generic'
        for name,uses in [('None',''),('Tier',tier),('Units',units),('Both',tier+units)]:
            yield tag+name,until(draft,uses+output(expr)),[230] if name=='Both' else None
        for token,expected in [(0,230),(1,150)]:
            local=one(draft,select,tier.replace('0:',str(token)+':')+select)
            local=one(local,live,live.replace('Invoice','Price'))
            label=tag+'Price'+str(token)
            yield label+'Cold',until(local,''),[]
            yield label+'Units',until(local,units+output(expr)),[expected]
            yield label+'Neither',until(local,output(expr)),None
            yield label+'Shadow',until(local,tier.replace('0:',str(1-token)+':')+units+output(expr)+
                                       '    behave @print(@tier)\n').replace(expr+')\n',expr+');\n'),[expected,1-token]
        wide=one(one(draft,'region Shop',decl+'region Shop'),invoice,invoice.replace(two,three))
        for reads in (False,True):
            src=one(wide,'return order(chosen)','return order(chosen) + @audit') if reads else wide
            label=tag+'Audit'+str(int(reads))
            yield label+'Cold',until(src,''),[]
            yield label+'Missing',until(src,tier+units+output(expr)),None
            yield label+'Present',until(src,tier+units+audit+output(expr)),[237 if reads else 230]
            yield label+'Expired',until(src,tier+units+'    {{\n'+audit+'    }};\n'+output(expr)),None
    for key in ('tier','units'):
        src=one(draft,invoice,invoice.replace(two,'(@'+key+')'))
        cold=one(until(src,''),live,tier+units+live)
        yield 'Narrow'+key,cold,(site(cold,'action live:'),'the receiver requires a symbol outside the declared cap')
    plain=one(draft,live,live.replace('Invoice','Price'))
    yield 'BarePrice',until(plain,''),(site(plain,'action live:'),'the receiver requires a symbol outside the declared cap')
    yield 'DirectOrders',draft.replace('order(live)','live()'),answers
    yield 'DirectReversed',policy(draft.replace('order(live)','live()')),reverse
    yield 'CopiedReversal',policy(private_copy()),copied


def alternate(which='',storage='local',verb='replace',run=True):
    # OtherSeller has a distinct entry, selector target and standard price.
    # At tier zero it chooses special, whose current price is 31.
    outer='OtherSelector' if 'outer' in which else 'SelectRate'
    inner='OtherPrice' if 'inner' in which else 'Price'
    roles='cap OtherSelector with (@tier);\ncap OtherPrice with (@units);\n'
    seller=draft[draft.index('data Offers'):draft.index('proc selectRate')]
    seller=policy(seller.replace('Offers','OtherSeller').replace('with Price','with '+inner))
    storage_decl='' if storage=='local' else ('data Holder[owner G] {\n'+field.replace(
        'with Price','with '+inner).replace('with SelectRate','with '+outer)+'\n}\n')
    src=one(draft,'data Checkout',roles+seller+storage_decl+'data Checkout')
    extra=f'''    const ref c = make Rate in g {{ price <- 31:UInt64 }};
    action cut:[-> UInt64] with {inner} in g = c;
    action regular:[-> UInt64] with {inner} in g = b;
    const ref s = make OtherSeller in g {{ standard = regular; special = cut }};
    action backup:[-> action[-> UInt64] with {inner} in g] with {outer} in g = s;
'''
    if storage=='field':
        extra+='    const ref holder = make Holder in g { offers = backup };\n'
    source='backup' if storage=='local' else 'holder.offers'
    store=f'    work.offers = {source};\n'
    src=one(src,make,extra+make)
    if verb=='build':
        src=one(src,make,make.replace('= list','= '+source))
        if not run:
            return src.split(live)[0]+end
        return until(src,tier+units+output('order(live)'))
    if not run:
        return src.split(live)[0]+store+end
    # Retain one selector and one price across replacement. After restoring
    # list, mutate its original Rate before both saved and live use.
    return until(src,tier+units+'''    action prior = work.offers;
    action locked = selectRate(prior);
    behave @print(order(live));
'''+store+'''    behave @print(order(live));
    action pinned = selectRate(work.offers);
    work.offers = list;
    c.price <- 37:UInt64;
'''+edit+'''    behave @print(order(live));
    behave @print(order(locked));
    behave @print(order(pinned));
    action old = selectRate(prior);
    behave @print(order(old))
''')


def changes():
    for storage in ('local','field'):
        src=alternate(storage=storage)
        yield storage+'Build',alternate(storage=storage,verb='build'),[62]
        yield storage+'Store',src,[230,62,238,238,74,238]
        for width in (32,64):
            yield storage+'Store'+str(width),moved(src,width),[230,62,238,238,74,238]
        for role in ('outer','inner','outerinner'):
            for verb in ('build','replace'):
                code=alternate(role,storage,verb,False)
                # The last statement is the unread initialization or replacement.
                actual='backup' if storage=='local' else 'holder.offers'
                lines=code.splitlines()
                pos=f'{len(lines)-2}:{lines[-3].index(actual)+1}'
                name=storage+role+verb
                yield name,code,(pos,v.wrong)
                yield name+'Later',code+later,(pos,v.wrong)


def trials():
    yield from isolate()
    yield from timing(draft,'order(live)')
    yield from traced(draft)
    yield from invoice_controls()
    yield from presentation()
    yield from changes()


def presentation():
    # Replace only the actual reads. Public needs on both actions remain.
    constant=one(draft,'self.price * @units','115:UInt64')
    constant=one(constant,'    if (@tier == 0:UInt64) { return self.standard }\n','')
    for key in ('tier','units'):
        src=one(constant,invoice,invoice.replace(two,'(@'+key+')'))
        cold=one(until(src,''),live,tier+units+live)
        yield 'ConstantNarrow'+key,cold,(site(cold,'action live:'),'the receiver requires a symbol outside the declared cap')
        supplied=tier if key=='tier' else units
        yield 'ConstantOwed'+key,until(constant,supplied+output('order(live)')),None
    yield 'Constant',until(constant,tier+units+output('order(live)')),[115]
    # Replace the field itself, retaining the same selector method with a new locator.
    swap='''    const ref other = make Offers in g { standard = cheap; special = full };
    action remote:[-> action[-> UInt64] with Price in g] with SelectRate in g = other;
'''
    for expr in ('live()','order(live)'):
        tag='Direct' if expr=='live()' else 'Generic'
        customer=until(one(draft,make,swap+make),tier+units+f'''    behave @print({expr});
    work.offers = remote;
    behave @print({expr});
    work.offers = list;
    behave @print({expr})
''')
        yield tag+'SameEntry',customer,[230,150,230]
    # No tier is available to the client while order enters the method.
    inside=one(draft,select,tier+select)
    yield 'StillInvoice',until(inside,units+output('order(live)')),None
    yield 'InsideInvoice',until(inside,tier+units+output('order(live)')),[230]
    yield 'TooNarrow',until(one(draft,live,live.replace('Invoice','SelectRate')),''),('42:5','the receiver requires a symbol outside the declared cap')
    # A distinct region may not supply the field's selector.
    src=alternate(verb='replace',run=False)
    start=src.index('    const ref c =')
    finish=src.index(make)
    other=src[start:finish].replace(' in g',' in h').replace('= b;', '= c;')
    bad=src[:start]+'    own region h:Shop <- make region {};\n'+other+src[finish:]
    yield 'OtherOwner',bad,('58:5',v.owner)
    yield 'ForeignConstruction',one(one(bad,'    work.offers = backup;\n',''),make,make.replace('= list','= backup')),('57:22',v.owner)
