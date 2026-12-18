"""Keep the two published callers unchanged and vary one boundary at a time."""
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'cap-handler'))
from handlers import v,one,site,stops

for stage in ('candidate','develop'):
    v.tools[stage]=v.work/stage/'build/bin/cod-booter'

draft=(here/'Catalog.cod').read_text()
installed=(here/'Inferred.cod').read_text()
tier='    effect @tier <- 0:UInt64;\n'
units='    effect @units <- 2:UInt64;\n'
save='    action saved = '
edit='    a.price <- 119:UInt64;\n'
write='    r.standard = r.special;\n'
bill='    behave @print(order(saved));\n'
bills=bill+'    behave @print(order(fresh))\n'
end='}\ndemo();\n'
later='func later() -> UInt64 { return (2:Int64) }\n'
earlier='''proc selectRate(action offers:[-> action[-> UInt64] from (@units) in G] from (@tier) in G)
    -> action[-> UInt64] from (@units) in G where [const owner G] {
    return offers()
}
'''
local='    action list = key >>= r;\n'
annotated='    action list:[-> action[-> UInt64] from (@units) in g] from (@tier) in g = key >>= r;\n'
concrete='''proc selectRate(r:const Offers in G) -> action[-> UInt64] from (@units) in G where [const owner G] {
    if (@tier == 0:UInt64) { return r.standard }
    return r.special
}
'''
fixed=(installed.split('data ReadTier')[0].split('\n',1)[1]+
       'data Offers'+installed.split('data Offers')[1].split('proc (const')[0]+concrete+
       'proc order'+installed.split('proc order')[1])
fixed=one(fixed,'    const ref key = make ReadTier in g {};\n'+local,'').replace('list()','selectRate(r)')


def before(src,statement):
    assert src.count(statement)==1
    return src.split(statement)[0]+end


def marked(src):
    if 'cap Price' in src:
        src=one(src,'    if (@tier', '    behave @print(10:UInt64);\n    if (@tier')
    else:
        src=one(src,'return @tier','behave @print(10:UInt64); return @tier')
    return one(one(src,'return self.price','behave @print(self.price); return self.price'),
               tier,'    behave @print(1:UInt64);\n'+tier).replace('(@tier)','(@tier,@print)').replace('(@units)','(@units,@print)')


def moved(src,width):
    code=one(src,'region Shop','array Growth[UInt64]:UInt8\nregion Shop')
    code=one(code,'make region {}',f'make region({width}:UInt64 -> ptr_bits) {{}}')
    return one(code,edit,'    const ref pad = make Growth(1048576:UInt64,7:UInt8) in g;\n'+edit)


def timing(src):
    yield 'Middle',src,[238,150]
    unchanged=one(src,write,'')
    yield 'Before',one(unchanged,save,write+save),[150,150]
    yield 'After',one(unchanged,edit,write+edit),[238,238]
    yield 'Special',one(src,tier,tier.replace('0:','1:')),[150,150]
    yield 'Late',one(one(src,tier,''),units,tier+units),None
    yield 'NoTier',one(src,tier,''),None
    yield 'NeitherOrder',before(src,units),[]
    for name,call in [('First','saved'),('Second','fresh')]:
        yield 'Missing'+name,one(src,units+bills,bill.replace('saved',call)),None
    yield 'NoRead',one(one(src,'self.price * @units','self.price'),units,''),None
    yield 'Repeat',one(src,bills,bills.rstrip()+';\n'+units.replace('2:','3:')+bill),[238,150,357]
    yield 'SameSymbol',same(src),[238,150]
    for width in (32,64):
        yield 'Move'+str(width),moved(src,width),[238,150]


def entries(src):
    trace=marked(src)
    yield 'Live',trace,[1,10,10,119,238,75,150]
    yield 'Cold',before(trace,tier),[1]
    yield 'Unused',before(trace,units),[1,10,10]
    call='list()' if src==installed else 'selectRate(list)'
    drop=before(trace,save).split(end)[0]+'    '+call+':void\n'+end
    yield 'Discard',drop,[1,10]
    yield 'NoTierDiscard',one(drop,tier,''),None


def same(src):
    return one(src,'val symbol @units:UInt64;\n','').replace('@units','@tier')


inferred_at='''proc selectAt(key:const ReadTier in G, r:const Offers in G, code:UInt64)
    -> action[-> UInt64] from (@tier) in G where [owner G] {
    action list = key >>= r;
    effect @tier <- code;
    return list()
}
'''
generic_at='''proc selectAt(action offers:[-> action[-> UInt64] with N in G] with M in G, code:UInt64)
    -> action[-> UInt64] with N in G ∀[cap M, cap N, const owner G] {
    effect @tier <- code;
    return selectRate(offers)
}
'''


def expiry(src):
    if src==installed:
        text=one(src,local+tier,'').replace('list()','selectAt(key,r,0:UInt64)')
        helper=inferred_at
    else:
        text=one(src,tier,'').replace('selectRate(list)','selectAt(list,0:UInt64)')
        helper=generic_at
    text=one(same(text),'proc order',helper+'proc order')
    pair=units.replace('units','tier')
    expired=one(text,pair,'')
    yield 'Again',text,[238,150]
    yield 'Restored',one(expired,save,pair.replace('2:','3:')+save),[357,225]
    yield 'Stop',before(expired,bills),[]
    yield 'Expired',expired,None
    yield 'One',text.replace(',0:UInt64)',',1:UInt64)'),[150,150]


def wrong_result(src):
    return one(src,'-> action[-> UInt64] with N in G ∀[cap M','-> action[-> UInt64] with M in G ∀[cap M')


def repeated(src):
    return one(one(wrong_result(src),'with N in G]','with M in G]'),'cap M, cap N','cap M')


def one_cap(src):
    return one(same(src),'cap Price with (@tier);\n','').replace('with Price in','with SelectRate in')


def head(src):
    return src.split('proc demo')[0]


def another(reverse=False):
    # The selector still needs tier. The second receipt needs boxes instead.
    start=draft.index('data Rate')
    stop=draft.index('proc selectRate')
    other=draft[start:stop].replace('Offers','Crates').replace('Rate','Crate').replace(
        'Price','Freight').replace('@units','@boxes')
    text=one(draft,'data Rate','val symbol @boxes:UInt64;\ncap Freight with (@boxes);\n'+other+'data Rate')
    second='''    const ref c = make Crate in g { price <- 7:UInt64 };
    action ship:[-> UInt64] with Freight in g = c;
    const ref y = make Crates in g { standard = ship; special = ship };
    action dispatch:[-> action[-> UInt64] with Freight in g] with SelectRate in g = y;
'''
    choose='    action shipping = selectRate(dispatch);\n'
    code=one(text,tier,second+tier+(choose if reverse else ''))
    before_bills=edit if reverse else choose+edit
    use='    {{ effect @boxes <- 3:UInt64; behave @print(order(shipping)) }};\n'
    return one(code,edit,before_bills+use)


cap_error='action arguments do not establish the same cap'


def conflicts():
    for tag,src in [('Different',draft),('Equal',same(draft))]:
        result=head(wrong_result(src))
        call=repeated(src)
        yield tag+'Body',result,(site(result,'offers()'),v.mismatch)
        first=site(call.split(write)[0],'selectRate(list)')
        yield tag+'Call',call,(first,cap_error)
    swapped=same(draft.replace('selectRate(list)','selectRate(list) where [Price,SelectRate,g]'))
    yield 'Swapped',swapped,('33:20',cap_error)


def coverage():
    for tag,src in [('Different',draft),('Equal',same(draft))]:
        yield tag+'Unused',head(repeated(src)),[]
    yield 'Unified',one_cap(repeated(draft)),[238,150]
    for i in (False,True):
        src=another(i)
        yield 'Alternate'+str(i),src,[21,238,150]
        yield 'MissingFreight'+str(i),one(src,'effect @boxes <- 3:UInt64; ',''),None
        yield 'MissingPrice'+str(i),one(src,units,''),None
    yield 'Explicit',draft.replace('selectRate(list)','selectRate(list) where [SelectRate,Price,g]'),[238,150]
    yield 'Labelled',draft.replace('selectRate(list)','selectRate(list) where [Price -> N, g -> G, SelectRate -> M]'),[238,150]
    yield 'BadOwner',one(draft,'with N in G] with M','with N in E] with M').replace('cap M,','const owner E, cap M,'),('19:42','an owner requires an input')
    yield 'WrongOffer',one(same(draft),'with Price in g]','with SelectRate in g]'),('31:5',v.wrong)
    yield 'BadAdmission',one(draft,'cap SelectRate with (@tier);','cap SelectRate;'),('32:5','the receiver requires a symbol outside the declared cap')


def direct(src):
    return (src.split('proc selectRate')[0]+'proc order'+
            src.split('proc order')[1].replace('selectRate(list)','list()'))


def isolated(src):
    return src.split('proc selectRate')[0]+before('proc demo'+src.split('proc demo')[1],tier)


def constant(src):
    return one(src,'self.price * @units','119:UInt64')


def enters_price():
    # Enter the returned action inside the generic helper too. Its cap
    # becomes due at that additional call, even if the body is constant.
    src=one(draft,'    return offers()', '''    action price = offers();
    order(price):void;
    return price''')
    order=src[src.index('proc order'):src.index('proc demo')]
    return one(one(src,order,''),'proc selectRate',order+'proc selectRate')


def extra():
    yield 'Direct',direct(draft),[238,150]
    yield 'Fixed',catalog_formal(),[238,150]
    yield 'Named',one(draft,'return offers()','action price = offers(); return price'),[238,150]
    yield 'Twice',one(before(marked(draft),units),'return offers()','offers():void; return offers()'),[1,10,10,10,10]
    yield 'NoRole',head(one(draft,'with N in G] with M','with M in G] with M')),('19:49',v.limit)
    yield 'NoInner',one(draft,'with N in G] with M','in G] with M'),('18:17',v.limit)
    yield 'TooDeep',one(draft,'-> UInt64] with N in G] with M',
                         '-> action[-> UInt64] with N in G] with N in G] with M'),('18:17',v.limit)
    yield 'UnusedLocal',isolated(draft),[]
    yield 'Constant',constant(draft),[119,119]
    yield 'Ceiling',one(constant(draft),units,''),None
    yield 'UnitsOnly',one(before(draft,units),tier,units),None
    yield 'SelectorCeiling',before(one(draft,'    if (@tier == 0:UInt64) { return self.standard }\n',''),units).replace(tier,''),None
    yield 'FixedUnused',before(draft,save),[]
    yield 'UnusedPrice',before(constant(draft),units),[]
    yield 'Shared',one_cap(draft),[238,150]
    yield 'Dual',enters_price(),None
    yield 'DirectDual',one(enters_price(),'order(price):void','price():void'),None
    yield 'DualConstant',constant(enters_price()),None
    yield 'DualCovered',one(one(enters_price(),units,''),tier,tier+units),[238,150]


def catalog_formal():
    start=draft.index('proc selectRate')
    helper=concrete.replace('from (@units)','with Price').replace('where [','∀[')
    text=draft[:start]+helper+draft[draft.index('proc order'):]
    return (text.split('    action list:')[0]+tier+text.split(tier)[1]).replace('selectRate(list)','selectRate(r)')


def calls_in_order():
    # Use an otherwise unused local supply of units during selection.
    # The receipt still requires a supply after that scope closes.
    helper=generic_at.replace('@tier','@units')
    src=one(draft,'proc order',helper+'proc order')
    src=src.replace('selectRate(list)','selectAt(list,3:UInt64)')
    yield 'DistinctInside',src,[238,150]
    yield 'DistinctExpired',one(src,units,''),None
    yield 'DistinctOwedNow',one(src,tier,''),None
    yield 'DistinctCold',before(src,units),[]
    # Swap both identities and their uses. The numbers stay the same,
    # but only the new selector symbol is sufficient at the first call.
    text=draft.replace('@tier','@tmp').replace('@units','@tier').replace('@tmp','@units')
    yield 'Exchange',text,[238,150]
    yield 'ExchangeCold',before(text,edit),[]
    yield 'ExchangeMissing',one(text,units.replace('@units','@tier'),''),None
    yield 'ExchangeEarly',one(text,tier.replace('@tier','@units'),''),None
    blank=one(before(draft,tier),'cap SelectRate with (@tier);','cap SelectRate;')
    blank=one(blank,'    action list:',tier+'    action list:')
    yield 'AmbientAtAssembly',blank,(site(blank,'action list:'),'the receiver requires a symbol outside the declared cap')
