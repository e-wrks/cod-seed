"""Build each comparison from the unmodified two-offer client in #77."""
from pathlib import Path
from itertools import product
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'cap-forwarding'))
import quotes
from quotes import v, one, stops, end, factor

source=(here/'Offers.cod').read_text()
caps='cap Ordinary;\ncap Pricing with (@factor);\n'
roles='∀[cap M, const owner G]'
selector=source[source.index('proc selectQuote'):source.index('proc choose')]
wrapper=source[source.index('proc choose'):source.index('proc demo')]
inside='selectQuote(old,fresh)'
supply='    effect @honor <- useOffer;\n'
first='    action locked = choose(1:UInt64, quoted, sample.price);\n'
second='    action current = choose(0:UInt64, quoted, sample.price);\n'
restore='    sample.price = quoted;\n'
bills='    behave @print(bill(locked));\n    behave @print(bill(current))\n'
edits='    r.n <- 119:UInt64;\n'
later='func later() -> UInt64 { return (2:Int64) }\n'
standard=[238,1190,800]
prices={'quoted':1190,'sample.price':800}
cap_error='action arguments do not establish the same cap'
owner_error='action arguments do not establish the same receiver owner'


def fixed(src):
    return src.replace('with M in G','with Pricing in G').replace(roles,'∀[const owner G]')


def installed(src):
    text=one(fixed(src),caps,'').replace('with Pricing','from (@factor)').replace(' with Ordinary','')
    return text.replace('.(())() -> UInt64 {','.(())() -> UInt64 from (@factor) {').replace(
        '∀[const owner G]','where [const owner G]')


def policy(n):
    return f'    effect @honor <- {n}:UInt64;\n'


def choice(src,x='quoted',y='sample.price',inverted=False,direct=False,clause=''):
    # Hold the arguments fixed between the calls, changing only the policy.
    def call(name,n):
        method='selectQuote' if direct else 'choose'
        prefix=policy(n) if direct else ''
        flag='' if direct else f'{n}:UInt64, '
        return prefix+f'    action {name} = {method}({flag}{x}, {y}){clause};\n'
    if direct:
        src=src[:src.index('proc choose')]+src[src.index('proc demo'):]
    return one(src,first+second,call('locked',int(not inverted))+call('current',int(inverted)))


def repeat(src):
    return one(src,bills,bills.rstrip()+''';
    {{
        effect @factor <- 2:UInt64;
        behave @print(bill(current));
        behave @print(bill(locked))
    }}
''')


def head(src):
    return src.split('proc demo')[0]


def unread(src):
    return src.split('    action current =')[0]+end


def renamed(src):
    renamed_selector=selector.replace('with M in G','with C in R').replace(roles,'∀[cap C, const owner R]')
    return one(src,selector,renamed_selector)


def separate(src,distinct_cap):
    role='cap N' if distinct_cap else 'const owner H'
    fresh='N in G' if distinct_cap else 'M in H'
    body=one(wrapper,'fresh:[-> UInt64] with M in G','fresh:[-> UInt64] with '+fresh)
    body=one(body,roles,roles[:-1]+', '+role+']')
    return one(src,wrapper,body)


def opposite(src):
    return one(src,inside,'selectQuote(fresh,old)')


def growth(src,width):
    code=one(src,'region Shop','array Growth[UInt64]:UInt8\nregion Shop')
    code=one(code,'make region {}',f'make region({width}:UInt64 -> ptr_bits) {{}}')
    return one(code,edits,'    const ref pad = make Growth(1048576:UInt64,7:UInt8) in g;\n'+edits)


def no_price_read(src):
    return one(one(src,'self.n * @factor','self.n'),'(self.n - 3:UInt64) * @factor','self.n - 3:UInt64')


def extra(src,split=False):
    if split:
        src=quotes.foreign(src)
        add='    const ref remote = make Scale in h { n <- 99:UInt64 }\n    action special:[-> UInt64] with Pricing in h = remote;\n'
    else:
        src=one(src,caps,caps+'cap Retail with (@factor);\n')
        add='    action special:[-> UInt64] with Retail in g = r;\n'
    return one(src,first,add+first)


def homogeneous(src):
    body=source[source.index('proc bill'):source.index('proc keep')]
    src=one(extra(src),'proc keep',body.replace('Pricing','Retail').replace('bill','charge')+'proc keep')
    src=one(src,first,'    action lower:[-> UInt64] with Retail in g = replacement;\n'+first)
    return one(src,second,one(second,'quoted, sample.price','special, lower')).replace('bill(current)','charge(current)')


def matrix(src):
    for direct,swap,inverted,same in product((False,True),(False,True),(False,True),(False,True)):
        x,y=('sample.price','quoted') if swap else ('quoted','sample.price')
        if same: y=x
        a,b=(prices[y],prices[x]) if inverted else (prices[x],prices[y])
        name=('Direct' if direct else 'Wrapper')+f'{int(swap)}{int(inverted)}{int(same)}'
        yield name,choice(src,x,y,inverted,direct),[238,a,b]


def expired(src):
    return one(src,factor,'    {{\n'+factor+'    }};\n')


def timing(src):
    yield 'Main',src,standard
    yield 'Repeated',repeat(src),standard+[160,238]
    yield 'Preview',src.split(factor)[0]+end,[238]
    yield 'Cold',src.split(restore)[0]+end,[]
    yield 'NoFactor',one(src,factor,''),None
    yield 'Expired',expired(src),None
    missing=one(src,supply,'')
    yield 'NoPolicy',missing.split(edits)[0]+end,None
    yield 'Late',one(missing,factor,policy(1)+factor),None
    for x in ('locked','current'):
        yield 'Only'+x,one(src,factor+bills,'    behave @print(bill('+x+'))\n'),None


def historical():
    prior=installed(source)
    for profile in ('first','checked'):
        yield profile,'Draft',source,('5:5',quotes.admission.read)
        for row in [*matrix(prior),*timing(prior)]:
            yield profile,*row
        for rev in (False,True):
            x,y=('special','price') if rev else ('price','special')
            split=installed(unread(choice(extra(source,True),x,y)))
            yield profile,'Split'+str(rev),split,('50:21','operand checking failed (code 6)')
            yield profile,'Lists'+str(rev),other_list(x,y),('54:21',v.wrong)
    for name,text in [('Draft',source),('Direct',choice(source,direct=True)),('Unused',head(source))]:
        yield 'reference',name,text,('30:42',v.limit)
    for profile in ('reference','trial'):
        for row in matrix(fixed(source)):
            yield profile,'Fixed'+row[0],*row[1:]


def explicit(src,clause):
    return one(src,inside,inside+clause)


def right_side():
    for label,clause in [('Infer',''),('Cap',' where [Pricing]'),('Owner',' where [g -> G]'),
                         ('Both',' where [Pricing,g]'),('Reversed',' where [g -> G,Pricing -> M]')]:
        for direct in (True,False):
            yield label+str(direct),choice(source,direct=direct,clause=clause),standard
        for j,inner in enumerate([' where [M,G]',' where [M -> M]',' where [G -> G,M -> M]']):
            yield label+str(j),explicit(choice(source,clause=clause),inner),standard
    yield 'Rename',renamed(source),standard
    yield 'Names',explicit(renamed(source),' where [G -> R,M -> C]'),standard
    yield 'OtherOrder',opposite(source),[238,800,1190]
    yield 'Retail',homogeneous(source),standard
    yield 'Word',source.replace('∀[','forall ['),standard
    yield 'OnlyChooser',head(source),[]
    yield 'Free',no_price_read(source),[119,119,80]
    yield 'FreeNoFactor',one(no_price_read(source),factor,''),None
    yield 'FreeExpired',expired(no_price_read(source)),None
    yield 'FreePreview',no_price_read(source).split(factor)[0]+end,[119]
    yield 'FreeDirect',one(no_price_read(source),factor+bills,'    behave @print(current())\n'),None
    yield 'EffectFreeOne',one(source,'self.n * @factor','self.n'),[119,119,800]
    yield 'ImmediateOnly',one(source,supply,'').split(restore)[0]+end,None
    yield 'ExpiredPolicy',one(source,supply,'    {{ effect @honor <- useOffer; }};\n'),None
    yield 'DirectMissing',one(choice(source,direct=True),policy(1),''),None
    yield 'EditSelector',one(source,'    return current','    return offered'),[238,1190,1190]
    for width in (32,64):
        yield 'Moved'+str(width),growth(repeat(source),width),standard+[160,238]


def conflicts():
    for cap,why in ((True,cap_error),(False,owner_error)):
        invalid=separate(source,cap)
        yield 'Renamed'+str(cap),head(renamed(invalid)),('37:12',why)
        repeated=one(invalid,first+second,(first+second).replace('quoted, sample.price','price, price'))
        yield 'Coincident'+str(cap),repeated,('37:12',why)
    for is_cap,swap,called,labelled in product((True,False),repeat=4):
        text=separate(source,is_cap)
        if swap: text=opposite(text)
        if labelled:
            call=inside if not swap else 'selectQuote(fresh,old)'
            text=one(text,call,call+' where [G -> G,M -> M]')
        if not called:text=head(text)
        yield f'Inside{int(is_cap)}{int(swap)}{int(called)}{int(labelled)}',text,('37:12',cap_error if is_cap else owner_error)
    for split,direct,swap,inverted,written in product((False,True),repeat=5):
        x,y=('special','price') if swap else ('price','special')
        prefix=f'Outside{int(split)}{int(direct)}{int(swap)}{int(inverted)}{int(written)}'
        text=extra(source,split)
        clause=' where [Pricing,g]' if written else ''
        text=unread(choice(text,x,y,inverted,direct,clause))
        # Both offers remain live. The call is rejected even if its result is unused.
        site=quotes.admission.site(text,'action locked = ')
        line=site.split(':')[0]
        yield prefix,text,(line+':21',v.owner if split else cap_error)


def last_under_two(src):
    return one(src,factor+bills,'    effect @factor <- 2:UInt64;\n    behave @print(bill(current))\n')


def interleaved(reverse):
    # Only the wrapper receives a policy value. The same Scale has two
    # presentations. Only the Ordinary receipt can run before factor.
    src=no_price_read(source)
    bindings=('    action simple:[-> UInt64] with Ordinary in g = r;\n'
              '    action small:[-> UInt64] with Ordinary in g = replacement;\n')
    choice_line='    action raw = choose(0:UInt64, simple, small);\n'
    pair=first+second
    src=one(src,pair,bindings+(choice_line+pair if reverse else pair+choice_line))
    return one(src,factor,'    behave @print(raw());\n'+factor)


def independent(reverse):
    src=homogeneous(source)
    if not reverse: return src
    both=first+one(second,'quoted, sample.price','special, lower')
    return one(src,both,both[len(first):]+first)


def marked(src):
    src=one(src,'    if (@honor','    behave @print(9:UInt64);\n    if (@honor')
    src=one(src,'{ return self.n','{ behave @print(11:UInt64); return self.n')
    return one(src,'{ return (self.n','{ behave @print(13:UInt64); return (self.n')


def additional():
    yield 'Reread',one(source,restore,''),[160,1190,800]
    yield 'OriginalPrices',one(source,edits+'    replacement.n <- 83:UInt64;\n',''),[230,1150,720]
    yield 'Marks',marked(source),[9,9,11,238,11,1190,13,800]
    yield 'ColdMarks',marked(source).split(restore)[0]+end,[9,9]
    yield 'HonorLate',one(source,factor,policy(0)+factor),standard
    yield 'PriceLate',last_under_two(source),[238,160]
    yield 'BothLoops',one(repeat(source),edits,'    r.n <- 163:UInt64;\n'),[326,1630,800,160,326]
    for reverse in (False,True):
        yield 'Interleave'+str(reverse),interleaved(reverse),[119,80,119,80]
        yield 'Alternating'+str(reverse),independent(reverse),standard
        for role in ('locked','current'):
            src=no_price_read(choice(source,inverted=reverse))
            yield 'Bare'+str(reverse)+role,one(src,factor+bills,'    behave @print('+role+'())\n'),None


def other_list(x,y):
    text=installed(unread(choice(extra(source),x,y)).replace('cap Retail with (@factor);\n','').replace('with Retail','from (@unit)'))
    text=one(text,'region Shop','val symbol @unit:UInt64;\nregion Shop')
    text=one(text,'data Scale','data Fixed { n:UInt64 }\nconst proc Fixed.(())() -> UInt64 from (@unit) { return self.n * @unit }\ndata Scale')
    text=one(text,'    action special:[-> UInt64] from (@unit) in g = r;','''    const ref separate = make Fixed in g { n <- 115:UInt64 }
    action special:[-> UInt64] from (@unit) in g = separate;
    effect @factor <- 10:UInt64;
    effect @unit <- 9:UInt64;''')
    return text


def boundaries():
    # A result context or active supply cannot change the two actual caps.
    mixed=unread(choice(extra(source),'price','special'))
    annotation='locked:[-> UInt64] with Pricing in g ='
    yield 'Annotated',one(source,'locked =',annotation),standard
    typed=one(mixed,'locked =',annotation)
    yield 'ExpectedOnly',typed,('51:51',cap_error)
    yield 'Ambient',one(typed,'    action locked',factor+'    action locked'),('52:51',cap_error)
    yield 'LostRetail',one(independent(False),'charge(current)','bill(current)'),('64:19',v.wrong)
    yield 'LostPricing',one(independent(False),'bill(locked)','charge(locked)'),('63:19',v.wrong)
    yield 'NextOwner',one(extra(source,True),second,
        '    action current = choose(0:UInt64, special, special) where [Pricing,h];\n'),[238,1190,990]
    yield 'Forced',explicit(head(source),' where [Pricing,G]'),('37:12',cap_error)
    yield 'Kind',explicit(head(source),' where [G -> M]'),('37:12',v.wrong)
    yield 'InvokeLimit',one(source,'    return current','    current():void; return current'),('32:5',v.limit)
    yield 'BoolLimit',one(source,'@honor:UInt64','@honor:bool'),('3:19','this value symbol type is outside')
