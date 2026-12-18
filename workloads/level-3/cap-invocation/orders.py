"""Keep each use of charge in its own supply scope."""
from pathlib import Path
from itertools import product
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'cap-agreement'))
from offers import v, one, stops, end

draft=(here/'Order.cod').read_text()
earlier=(here/'Earlier.cod').read_text()
units='    effect @units <- 5:UInt64;\n'
boxes='    effect @boxes <- 4:UInt64;\n'
local_units='        effect @units <- 2:UInt64;\n'
local_boxes='        effect @boxes <- 3:UInt64;\n'
pairs=('item,box','box,item','item,item','box,box')
fixed=('byProduct','byFreight','byItems','byParcels')
totals=[47,79,49,77]
rates=[18,18,14,22]
both=units+boxes
# Each bit represents one public obligation remaining at the customer.
owes=(0,3,1,2)
def supplies(mask):
    return (units if mask&1 else '')+(boxes if mask&2 else '')


def customer(src,mask,statements):
    return src.split(both)[0]+supplies(mask)+statements+end


def output(calls):
    return ';\n'.join('    behave @print('+expr+')' for expr in calls)+'\n'


def call(i,legacy=False):
    return (fixed[i] if legacy else 'order')+'('+pairs[i]+')'


def single(src,i=0,mask=0,legacy=False):
    return customer(src,mask,output([call(i,legacy)]))


def effect_free(src):
    return one(one(src,'self.rate * @units','self.rate'),'self.rate * @boxes','self.rate')


def matrix(src,legacy):
    for free in (False,True):
        text=effect_free(src) if free else src
        answers=rates if free else totals
        yield 'Full'+str(free),text,answers
        for i,mask in product(range(4),repeat=2):
            want=[answers[i]] if owes[i] & ~mask == 0 else None
            yield f'Row{int(free)}{i}{mask}',single(text,i,mask,legacy),want


def scope_controls(src,legacy):
    # Move the boxes installation into the first scope. The second
    # use then needs the customer's boxes, even if it reads only a rate.
    moved=src.replace(local_boxes,'',1).replace(local_units,local_units+local_boxes,1)
    yield 'Moved',single(moved,legacy=legacy),None
    yield 'MovedOuter',single(moved,0,2,legacy),[58]
    yield 'MovedFree',single(effect_free(moved),legacy=legacy),None
    yield 'NoUnits',single(src.replace(local_units,'',1),legacy=legacy),None
    yield 'NoBoxes',single(src.replace(local_boxes,'',1),legacy=legacy),None
    yield 'NoUnitsRestored',single(src.replace(local_units,'',1),0,1,legacy),[68]
    for i in (1,2,3):
        expired='    {{\n'+supplies(owes[i])+'    }};\n'
        yield 'Expired'+str(i),customer(src,0,expired+output([call(i,legacy)])),None
    # Each order must restore both surrounding values for later calls.
    sequence=[0,1,0,2,3,1]
    yield 'Repeated',customer(src,3,output([call(i,legacy) for i in sequence])),[totals[i] for i in sequence]
    inner='    {{\n        effect @units <- 6:UInt64;\n        effect @boxes <- 8:UInt64;\n'
    line=output([call(1,legacy)])
    yield 'Shadow',customer(src,3,line.rstrip()+';\n'+inner+line+'    }};\n'+line),[79,130,79]
    yield 'After',customer(src,0,output([call(0,legacy)]).rstrip()+';\n'+line),None


def constant(src):
    return one(src,'    return p()','    return 17:UInt64')


def early():
    for profile in ('first','checked'):
        yield profile,'Proposed',draft,('5:5','source read failed (code 25)')
        for row in [*matrix(earlier,True),*scope_controls(earlier,True)]:
            yield profile,*row
    yield 'reference','Draft',draft,('14:12',v.limit)
    yield 'reference','Supplier',single(draft),('14:12',v.limit)
    for tool in ('reference','trial'):
        yield tool,'NeverCalled',customer(constant(draft),0,output([call(i) for i in range(4)])),[34]*4


def immediate(src):
    return one(one(src,'region Shop','val symbol @audit:UInt64;\nregion Shop'),
               'return p()','return p() + @audit')


def fee(src,unused,cover=False,reverse=False):
    # The UInt64 method is the one actually called in charge.
    code=one(src,'region Shop','val symbol @audit:UInt64;\nregion Shop')
    sibling='fee' if unused else 'other'
    methods=['proc fee(n:UInt64) -> UInt64 { return n }',
             'proc '+sibling+'(n:bool) -> UInt64 { return auditRate() }']
    if reverse:methods.reverse()
    code=one(code,'proc charge','proc auditRate() -> UInt64 { return @audit }\n'+'\n'.join(methods)+'\nproc charge')
    install='effect @audit <- 8:UInt64; ' if cover else ''
    return one(code,'return p()',install+'return fee(p())')


def through(src):
    helper='''proc pass(action x:[-> UInt64] with K in R) -> UInt64 ∀[cap K, const owner R] {
    return charge(x) where [R -> G,K -> M]
}
'''
    body=src.replace('charge(goods)','pass(goods)').replace('charge(shipping)','pass(shipping)')
    return one(body,'proc order',helper+'proc order')


def controls():
    for n,src in enumerate((draft,effect_free(draft))):
        answers=rates if n else totals
        yield 'Unused'+str(n),customer(constant(src),0,output([call(i) for i in range(4)])),[34]*4
        yield 'NoInvocations'+str(n),customer(src,0,''),[]
        for i,expr in enumerate(('charge(item)','charge(box)')):
            yield f'Charge{n}{i}',customer(src,0,output([expr])),None
            yield f'Covered{n}{i}',customer(src,1<<i,output([expr])),[[7,11][i] if n else [35,44][i]]
        yield 'Direct'+str(n),src.replace('charge(goods)','goods()').replace('charge(shipping)','shipping()'),answers
        yield 'Swapped'+str(n),src.replace('charge(goods)','shipping()').replace('charge(shipping)','goods()'),[answers[i] for i in [1,0,2,3]]
        yield 'Forward'+str(n),through(src),answers
        yield 'PartialForward'+str(n),single(through(src)),[answers[0]]
        yield 'MissingForward'+str(n),single(through(src),1,1),None
        yield 'Explicit'+str(n),one(one(src,'charge(goods)','charge(goods) where [A,G]'),
              'charge(shipping)','charge(shipping) where [G -> G,B -> M]'),answers
    yield 'Immediate',single(immediate(draft)),None
    install='    effect @audit <- 8:UInt64;\n'
    yield 'ImmediateBoth',customer(immediate(draft),0,install+output([call(0)])),[63]
    yield 'ImmediateFirst',single(one(immediate(draft),local_units,local_units+install)),None
    yield 'WithoutInvocation',single(one(immediate(draft),'return p() +','return 17:UInt64 +')),None
    yield 'ImmediateOnly',customer(one(immediate(draft),'return p() +','return 17:UInt64 +'),0,
                                  install+output([call(1)])),[50]
    for rev in (False,True):
        required=fee(draft,True,reverse=rev)
        yield 'Family'+str(rev),single(required),None
        yield 'FamilyPaid'+str(rev),customer(required,0,install+output([call(0)])),[47]
        yield 'FamilyLocal'+str(rev),single(fee(draft,True,True,rev)),[47]
        yield 'Disjoint'+str(rev),single(fee(draft,False,reverse=rev)),[47]


def concrete():
    caps='cap Items with (@units);\ncap Freight with (@boxes);'
    text=one(earlier,'region Shop {}','region Shop {}\n'+caps)
    for symbol,cap in (('units','Items'),('boxes','Freight')):
        clause=' from (@'+symbol+')'
        text=one(text,'UInt64'+clause+' {','UInt64 {')
        text=text.replace(clause,' with '+cap)
    return text.replace('where [','∀[')


def identity():
    folder=v.out/'trial'
    folder.mkdir(parents=True,exist_ok=True)
    declaration='val symbol @units:UInt64;'
    for home in ('Policy','Replica'):
        (folder/(home+'.cod')).write_text('export '+declaration+'\n')
    for mode in ('using symbol','symbol from'):
        for home in ('Policy','Replica'):
            imports=f'using symbol "./../Policy.cod" @units;\n{mode} "./../{home}.cod" @units as @quantity;'
            for free in (0,1):
                name=mode.split()[0]+home+str(free)
                src=one(effect_free(draft) if free else draft,declaration,imports)
                src=one(src,local_units,local_units.replace('@units','@quantity'))
                same=home=='Policy'
                yield name,single(src),([18 if free else 47] if same else None)
                yield name+'Outer',single(src,0,1),[18 if free else (47 if same else 68)]


def ceilings():
    # Charge can cover part of a ceiling before invoking the action.
    for i in range(4):
        inside=one(draft,'return p()','effect @units <- 9:UInt64; return p()')
        mask=owes[i]&2
        yield f'Inside{i}',single(inside,i,mask),[[96,107,126,77][i]]
        if mask:
            yield f'InsideMissing{i}',single(inside,i),None
    for free in (0,1):
        src=one(effect_free(draft) if free else draft,'Freight with (@boxes)','Freight with (@units,@boxes)')
        for i,mask in product(range(4),repeat=2):
            due=owes[i]|1
            yield f'Wider{free}{i}{mask}',single(src,i,mask),[(rates if free else totals)[i]] if due & ~mask==0 else None
    # A method allowed to read no symbols needs neither customer supply.
    plain=one(one(effect_free(draft),'Items with (@units)','Items'),'Freight with (@boxes)','Freight')
    yield 'Empty',customer(plain,0,output([call(i) for i in range(4)])),rates
    traced=one(one(draft,'return self.rate * @units','behave @print(1:UInt64); return self.rate * @units'),
               'return self.rate * @boxes','behave @print(2:UInt64); return self.rate * @boxes')
    yield 'Entered',traced,[1,2,47,2,1,79,1,1,49,2,2,77]
    yield 'Cold',customer(constant(traced),0,output([call(i) for i in range(4)])),[34]*4


def retained():
    keep='''proc keep(action p:[-> UInt64] with K in R) -> action[-> UInt64] with K in R ∀[cap K, const owner R] { return p }
'''
    src=one(draft,'proc charge',keep+'proc charge')
    for name,text in (
        ('Inferred',one(draft,'return p()','action a = p; return a()')),
        ('Declared',one(draft,'return p()','action a:[-> UInt64] with M in G = p; return a()')),
        ('Kept',one(src,'charge(goods)','charge(keep(goods))')),
        ('Returned',one(src,'return p()','action a = keep(p); return a()')),
    ):
        yield name,single(text),[47]
        yield name+'Missing',single(text,1),None
        yield name+'Full',text,totals


def installed_generic():
    # Retain just the first order. Try the historical effect parameter.
    text=single(earlier,0,3,True)
    text=text[:text.index('proc byFreight')]+text[text.index('proc demo'):]
    text=text[:text.index('proc shippingCharge')]+text[text.index('proc byProduct'):]
    return one(text,'from (@units) in G) -> UInt64 where [const owner G]',
               'from F in G) -> UInt64 where [F, const owner G]').replace('shippingCharge(','charge(')


def overlapping():
    # The same canonical symbol can also be an unconditional read in
    # charge. Even Freight then needs units when called outside scope one.
    text=one(draft,'return p()','return p() + @units')
    yield 'Overlapping',single(text),None
    yield 'OverlappingPaid',single(text,0,1),[54]
    yield 'OverlappingFree',single(effect_free(text)),None
    yield 'OverlappingUnused',single(one(text,'return p() +','return 17:UInt64 +'),1,1),[41]
