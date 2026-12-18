"""Stage the #77 orders and give each remaining catalog demand its own use."""
from itertools import product
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'three-stops'))
import suite as stops
from suite import one, inferred, end, v

orders=(here/'Orders.cod').read_text()
idle=(here/'Idle.cod').read_text()
v.tools['reference']=v.work/'reference/build/bin/cod-booter'
write='    x = s.item;'
late='    effect @units <- 3:UInt64;'
early='    effect @units <- 2:UInt64;'
show='    behave @print(2:UInt64)\n'
use='    behave @print(first());\n    behave @print(second())'
prices='    q.price <- 11:UInt64;\n    z.price <- 19:UInt64;\n'


def route(text,form):
    if form=='local': return text
    edit='    action y = s.item;' if form=='fresh' else '    r.item = s.item;\n    action y = r.item;'
    return one(text,write,edit).replace('second = x','second = y').replace('@print(x())','@print(y())')


def incompatible(kind):
    src=idle
    if kind=='Owner':
        src=one(src,'    const ref z = make Quote in g','    own region h:Shop <- make region {};\n    const ref z = make Quote in h')
        src=one(src,' in g = z',' in h = z')
        return one(src,'s = make Rates in g','s = make Rates in h')
    if kind=='Checked':
        head='''using "std:exceptions" Exception;
data Broken <: Exception { n:UInt64 }
'''
        src=head+src
        suffix=' throwing Broken'
        result='UInt64'
        body='if (self.price == 0:UInt64) { throw Broken { n <- 7:UInt64 } }; return self.price'
    else:
        suffix=''
        result='bool'
        body='return self.price == 1:UInt64'
    extra=f'''data Second {{ price:UInt64 }}
const proc Second.(())() -> {result}{suffix} {{ {body} }}
data Other[owner G] {{ action item:[-> {result}]{suffix} in G }}
'''
    src=one(src,'proc demo()',extra+'proc demo()')
    src=one(src,'z = make Quote','z = make Second')
    src=one(src,'low:[-> UInt64]',f'low:[-> {result}]'+suffix)
    return one(src,'s = make Rates','s = make Other')


def catalog(stage=3,market=True,tier=True,units=True,form='local'):
    src=inferred(stops.catalog.split('    effect @market <-')[0])+'    action x = catalog.away;\n'
    if market:src+='    effect @market <- 0:UInt64;\n'
    if form=='field':src+='    catalog.away = chooseMarket();\n    action y = catalog.away;\n'
    elif form=='fresh':src+='    action y = chooseMarket();\n'
    else:src+='    x = chooseMarket();\n'
    src+='    behave @print(2:UInt64);\n'
    if stage>=2:
        if tier:src+='    effect @tier <- 0:UInt64;\n'
        src+=f"    action selected = {'x' if form=='local' else 'y'}();\n    behave @print(3:UInt64);\n"
    if stage==3:
        if units:src+='    effect @units <- 10:UInt64;\n'
        src+='    behave @print(selected())\n'
    return src+end


def separate(text):
    # Only the new market can select this quote. Its input must survive x.
    extra='''val symbol @extra:UInt64;
data Extra { price:UInt64 }
const proc Extra.(())() -> UInt64 {
    behave @print(14:UInt64);
    return self.price * @extra
}
data More[owner G] { action item:[-> UInt64] in G }
proc (const More in G).(())(code:UInt64) -> action[-> UInt64] in G ∀[const owner G] {
    return self.item
}
'''
    src=one(text,'data ReadMarket',extra+'data ReadMarket')
    return one(src,'    action home = source >>= localRates;','''    const ref plus = make Extra in g { price <- 14:UInt64 };
    action saved:[-> UInt64] in g = plus;
    const ref more = make More in g { item = saved };
    action home = source >>= more;''')


def plans(form):
    yield 'Both',orders,[22,52]
    yield 'Price',one(orders,late,prices+late),[34,58]
    yield 'Repeat',one(orders,use,use+';\n'+prices+use),[22,52,34,58]
    yield 'Cold',orders.split(late)[0]+show+end,[2]
    for name,tail in [('First','    behave @print(first())'),('Second','    behave @print(second())'),('Both',use)]:
        yield 'Missing'+name,orders.split(late)[0]+tail+'\n'+end,None
    yield 'EarlyExpired',one(orders,late,'    {{ '+early+' behave @print(8:UInt64) }};'),None
    yield 'Reverse',orders.split(late)[0]+'''    {{ effect @units <- 2:UInt64; behave @print(second()) }};
    effect @units <- 5:UInt64;
    behave @print(first())
'''+end,[35,36]
    yield 'Shadow',one(orders,use,'''    behave @print(first());
    {{ effect @units <- 5:UInt64; behave @print(second()) }};
    behave @print(second())'''),[22,86,52]
    saved=one(orders,write,'    action saved = x;\n'+write)
    saved=one(saved,use,use+''';
    behave @print(saved());
    q.price <- 11:UInt64;
    z.price <- 19:UInt64;
    behave @print(saved());
    behave @print(first());
    behave @print(second())''')
    yield 'Saved',saved,[22,52,21,33,34,58]
    if form=='local':
        yield 'Block',one(orders,write,'    {{ '+early+' x = s.item }};'),[22,52]
        yield 'BlockExpired',one(one(orders,write,'    {{ '+early+' x = s.item }};'),late,''),None
        yield 'BlockCold',one(orders.split(late)[0]+show+end,write,'    {{ x = s.item }};'),[2]
        yield 'Repeated',one(orders,late,'    x = r.item;\n'+late).replace(use,use+';\n    behave @print(x())'),[22,52,21]


def dormant():
    yield 'Idle',idle,[2]
    yield 'Late',one(idle,show,late+'\n    behave @print(x())\n'),[51]
    yield 'Shadow',one(one(idle,write,early+'\n'+write),show,late+'\n    behave @print(x())\n'),[51]
    yield 'Missing',one(idle,show,'    behave @print(x())\n'),None


def failed(raises):
    code=inferred(stops.catalog)
    code='''using "std:exceptions" Exception;
data Broken <: Exception { n:UInt64 }
'''+one(code,'ReadMarket.(())() -> UInt64 {','ReadMarket.(())() -> UInt64 throwing Broken {')
    code=one(code,'    return @market','''    defer { behave @print(29:UInt64) };
    if ('''+str(raises).lower()+''') { throw Broken { n <- 66:UInt64 } };
    return @market''')
    return code.split('    effect @market <-')[0]+'''    action x = catalog.away;
    val pending <- 41:UInt64;
    effect @market <- 0:UInt64;
    try {
        x = chooseMarket();
        (pending <- 42:UInt64):void
    } catch (err:const Broken) { behave @print(err.n) };
    behave @print(pending);
    effect @tier <- 0:UInt64;
    action chosen = x();
    effect @units <- 10:UInt64;
    behave @print(chosen())
'''+end


def stages():
    for stage in (1,2,3):
        for mask in product((False,True),repeat=stage):
            m,t,n=mask+(False,)*(3-stage)
            text=catalog(stage,m,t,n)
            yield f'Stop{stage}' + ''.join(str(int(x)) for x in mask),text,([1,9,2,10,3,115,1150][:2*stage+1] if all(mask) else None)
    src=catalog()
    yield 'Saved',one(one(src,'    x = chooseMarket();','    action saved = x;\n    x = chooseMarket();'),
        '    behave @print(selected())','''    behave @print(selected());
    action prior = saved();
    behave @print(prior())'''),[1,9,2,10,3,115,1150,10,75,750]
    yield 'ExpiredMarket',one(src,'    effect @market <- 0:UInt64;','    {{ effect @market <- 0:UInt64; behave @print(5:UInt64) }};'),None
    yield 'ExpiredTier',one(src,'    effect @tier <- 0:UInt64;','    {{ effect @tier <- 0:UInt64; behave @print(5:UInt64) }};'),None
    yield 'ExpiredUnits',one(src,'    effect @units <- 10:UInt64;','    {{ effect @units <- 10:UInt64; behave @print(5:UInt64) }};'),None
    yield 'Cancel',failed(True),[1,9,29,66,41,10,75,750]
    yield 'Delivered',failed(False),[1,9,29,42,10,115,1150]
    yield 'Three',one(inferred(stops.catalog),'    action chooseQuote = chooseMarket();',
                     '    action chooseQuote = catalog.away;\n    chooseQuote = chooseMarket();'),stops.trace()


def historical():
    for profile in ('first','checked','reference','trial'):
        old=profile in ('first','checked')
        for form in ('local','field','fresh'):
            for name,src,want in plans(form):
                text=route(src,form)
                if old and form=='local':
                    site='22:5' if name=='Saved' else '21:5'
                    if name.startswith('Block'):continue
                    want=(site,'operand checking failed (code 7)')
                elif profile=='reference' and form=='local' and name!='Block':
                    want=None
                yield profile,form+name,text if old else inferred(text),want
    for profile in ('base','reference','trial'):
        for form in ('local','field','fresh'):
            for name,src,want in dormant():
                if form=='local' and profile!='trial' and name!='Shadow':
                    want=None
                yield profile,'Simple'+form+name,route(src,form),want


def independent():
    for kind,site,issue in [('Owner','17:9',v.owner),('Result','19:9',v.wrong),('Checked','21:9',v.wrong)]:
        text=incompatible(kind)
        yield kind,text,(site,issue)
        yield kind+'Later',text.split('demo();')[0]+'func later() -> UInt64 { return (2:Int64) }\n',(site,issue)


def secondary():
    # An independent leaf and rates table give the two inner signatures
    # different symbol sources despite identical scalar invocation types.
    text=separate(catalog())
    last='    behave @print(selected())'
    yield 'Omitted',text,None
    yield 'Supplied',one(text,last,'    effect @extra <- 5:UInt64;\n'+last),[1,9,2,10,3,14,70]
    yield 'Dormant',separate(catalog(2)),[1,9,2,10,3]
    clean=one(text,'    action selected = x();','    action other = catalog.away;\n    action selected = other();')
    yield 'Source',clean,[1,9,2,10,3,75,750]
    yield 'Joined',one(one(text,'    action selected = x();','    action selected = join(x);'),
                       last,'    effect @extra <- 5:UInt64;\n'+last),[1,9,2,3,10,14,70]
    yield 'JoinedOmit',one(text,'    action selected = x();','    action selected = join(x);'),None
    for name,src,want in [('Entry',text,[1,9,2,10,3,14,0]),
                          ('Both',one(text,last,'    effect @extra <- 5:UInt64;\n'+last),[1,9,2,10,3,14,70])]:
        yield 'Early'+name,one(src,'    x = chooseMarket();','    effect @tier <- 1:UInt64;\n    x = chooseMarket();'),want


def layered():
    for name,src,want in stages():
        yield 'trial','Catalog'+name,src,want
    for stage in (1,2,3):
        for form in ('field','fresh','local'):
            for has_market in (False,True):
                text=catalog(stage,has_market,form=form)
                expected=[1,9,2,10,3,115,1150][:2*stage+1] if has_market else None
                for profile in ('reference','trial'):
                    want=None if profile=='reference' and form=='local' else expected
                    yield profile,f'Compare{form}{stage}{int(has_market)}',text,want
    for name,src,want in secondary():
        if name.startswith('Early'):
            yield 'reference',name,src,want
            if name=='EarlyEntry':want=None
        yield 'trial',name,src,want


def cleanup(fire):
    code=one(failed(False),'using "std:exceptions" Exception;', '''using "std:exceptions" { Exception, UnhandledDeferError };
array Words[UInt64]:UInt64
proc finish() -> void {
    const ref words = make Words(1:UInt64,0:UInt64);
    words['''+str(int(fire))+''':UInt64]:void
}''')
    code=one(code,'    if (code == 0:UInt64) { return self.home }',
             '''    defer { behave @print(30:UInt64); finish() };
    if (code == 0:UInt64) { return self.home }''')
    return one(code,' { behave @print(err.n) };',
               ' { behave @print(err.n) } catch (bad:const UnhandledDeferError) { behave @print(91:UInt64) };')


def distinct():
    # The old and new receivers request independent symbols.
    extra='''val symbol @count:UInt64;
data Second { price:UInt64 }
const proc Second.(())() -> UInt64 { return self.price * @count }
data Other[owner G] { action item:[-> UInt64] in G }
'''
    src=one(inferred(orders),'proc demo()',extra+'proc demo()')
    src=one(src,'z = make Quote','z = make Second')
    src=one(src,'s = make Rates','s = make Other')
    return src


def growth(source,width):
    code=one(source,'region Shop','array Growth[UInt64]:UInt8\nregion Shop')
    code=one(code,'make region {}',f'make region({width}:UInt64 -> ptr_bits) {{}}')
    return one(code,prices,'    const ref pad = make Growth(1048576:UInt64,7:UInt8) in g;\n'+prices)


def observed():
    # Entry markers expose any eager or repeated work at a write or bind.
    code=one(inferred(orders),'return self.price * @units','behave @print(self.price); return self.price * @units')
    code=one(code,'return n + 1:UInt64','behave @print(40:UInt64); return n + 1:UInt64')
    code=one(code,write,'    behave @print(1:UInt64);\n'+write)
    code=one(code,late,'    behave @print(2:UInt64);\n'+late)
    yield 'Marked',code,[1,2,7,40,22,17,40,52]
    yield 'ColdMarked',code.split(late)[0]+end,[1,2]
    yield 'SavedAcrossBlock',one(one(inferred(orders),write,'    action prior = x;\n    {{ x = s.item }};'),
        use,'    behave @print(prior());\n'+use+';\n    behave @print(x())'),[21,22,52,51]
    yield 'UpdatedFields',one(inferred(orders),late,'''    r.item = s.item;
    x = r.item;
    q.price <- 11:UInt64;
    z.price <- 19:UInt64;
'''+late),[34,58]
    yield 'ReadAgain',one(one(inferred(orders),write,'    action saved = x;\n'+write),
        use,use+';\n    behave @print(x());\n    behave @print(saved())'),[22,52,51,21]
    yield 'CancelCleanup',cleanup(True),[1,9,29,30,91,41,10,75,750]
    yield 'PublishCleanup',cleanup(False),[1,9,29,30,42,10,115,1150]


def limits():
    src=distinct()
    yield 'BothEffects',one(src,late,'    effect @count <- 2:UInt64;\n'+late),[22,35]
    yield 'NoEffects',src.split(late)[0]+show+end,[2]
    yield 'MissingCount',src,None
    yield 'MissingUnits',one(src,late,'    effect @count <- 2:UInt64;'),None
    # This profile joins the demands of the entire mutable local.
    # Preserve the conservative stops and the independent field control.
    yield 'FirstAlone',one(src,use,'    behave @print(first())'),None
    for binding,expected in [('x',None),('r.item',[21])]:
        saved=one(src,write,'    action prior = '+binding+';\n'+write)
        yield 'Prior'+binding.replace('.',''),one(saved,use,'    behave @print(prior())'),expected


def additional():
    yield 'ViaLocal',one(inferred(orders),write,'    action y = s.item;\n    x = y;'),[22,52]
    yield 'Written',one(inferred(orders),'action x = r.item;', 'action x:[-> UInt64] in g = r.item;'),[22,52]
    yield 'ColdField',one(catalog(1,False),'    x = chooseMarket();','    x = catalog.home;'),[1,2]
    yield 'WrongDepth',one(catalog(1),'x = chooseMarket();','x = localRates.special;'),('78:9',v.wrong)
    miss=one(failed(True),'catch (err:const Broken) { behave @print(err.n) }',
             'catch (err:const IndexOutOfBoundsError) { behave @print(13:UInt64) }')
    yield 'Unhandled',one(miss,'"std:exceptions" Exception','"std:exceptions" { Exception, IndexOutOfBoundsError }'),('84:13',v.fault)
    for form in ('local','field','fresh'):
        for i in (0,1):
            text=one(catalog(form=form),'    effect @market <- 0:UInt64;',
                     f'    effect @market <- {i}:UInt64;')
            yield f'Branch{form}{i}',text,[1,9,2,10,3,75,750] if i else [1,9,2,10,3,115,1150]
