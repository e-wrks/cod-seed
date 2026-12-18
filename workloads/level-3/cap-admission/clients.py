"""The #72 caller, with one changed obligation at a time."""
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'three-stops'))
import suite as stops
from suite import v, one

v.tools['reference']=v.work/'reference/build/bin/cod-booter'
source=(here/'Sample.cod').read_text()
historical=(here/'Explicit.cod').read_text()
declaration='val symbol @factor:UInt64;'
audit='val symbol @audit:UInt64;\n'
inner='    effect @factor <- 2:UInt64\n'
outer='    effect @factor <- 10:UInt64\n'
zero='    effect @audit <- 0:UInt64\n'
unit='    effect @audit <- 1:UInt64\n'
test='    behave @print(test());\n'
bill='    behave @print(bill(price))\n'
product='self.n * @factor'
cap='cap Pricing with (@factor);'
rejected='the receiver requires a symbol outside the declared cap'
read='source read failed (code 25)'
plain=one(source,'cap Ordinary;\n'+cap+'\n','').replace(' with Pricing','').replace(' with Ordinary','')
nominal=one(source,'cap Ordinary;\n'+cap,'type Ordinary;\ntype Pricing;')
nominal=one(nominal,'data Scale {','data Scale <: Pricing {')
nominal=one(nominal,'[owner G] {','[owner G] <: Ordinary {')
free=one(source,product,'self.n')
two=one(source,declaration,declaration+'\n'+audit.rstrip())
wide=one(two,cap,'cap Pricing with (@factor, @audit);')
both=one(one(wide,inner,inner+zero),outer,outer+unit)
more=one(both,product,product+' + @audit')


def site(src,prefix):
    matches=[(i,line.index(prefix)+1) for i,line in enumerate(src.splitlines(),1)
             if line.lstrip().startswith(prefix)]
    assert len(matches)==1,(prefix,matches)
    return '%d:%d'%matches[0]


def stop(name,src,prefix='action test:'):
    return name,src,(site(src,prefix),rejected)


def cold(src):
    return one(src,test+bill,'')


def present(src):
    return src.split('    const ref sample')[0]+'}\ndemo();\n'


def expired(src):
    return one(one(src,outer,''),test,'    {{\n'+outer.rstrip()+';\n'+test+'    }};\n')


def basic():
    yield 'Sample',source,[230,1150]
    around=one(one(source,outer,''),'    const ref r =',outer+'    const ref r =')
    yield 'AroundBoth',around,[230,1150]
    yield stop('EarlierAmbient',cold(one(around,inner,'')))
    yield 'Cold',cold(one(source,outer,'')),[]
    yield 'OnlyTest',one(one(source,outer,''),bill,''),[230]
    yield 'Missing',one(source,outer,''),None
    yield 'Expired',expired(source),None
    yield 'Again',one(source,bill,bill.rstrip()+';\n'+test+bill),[230,1150,230,1150]
    yield stop('Ambient',one(source,inner,''))
    yield stop('Unused',cold(one(source,inner,'')))
    yield stop('NeverEnter',one(cold(one(source,inner,'')),'demo();',''))
    yield 'EmptyNeeds',free,[115,115]
    yield 'EmptyMissing',one(free,outer,''),None
    yield 'EmptyExpired',expired(free),None
    yield stop('EmptyField',cold(one(free,inner,'')))
    yield 'EmptyFieldOnly',one(one(free,outer,''),bill,''),[115]
    bind='    action price:'
    extra='    action simple:[-> UInt64] with Ordinary in g = r;\n'
    free_local=one(free,'price = price }','price = price };')
    both_caps=one(one(free_local,bind,extra+bind),outer,'    behave @print(simple());\n'+outer)
    yield 'TwoCaps',both_caps,[115,115,115]
    narrow=one(both_caps,"    behave @print(simple());\n","")
    yield stop("TooNarrow",one(narrow,"return self.n }","return "+product+" }"),"action simple:")
    yield 'NoSupplies',one(one(one(free,'cap Ordinary;\n'+cap,'cap Ordinary;'),inner,''),outer,'').replace('with Pricing','with Ordinary'),[115,115]
    yield 'Wider',both,[230,1150]
    yield 'ReadsBoth',more,[230,1151]
    yield 'BothCold',cold(one(one(both,outer,''),unit,'')),[]
    yield 'NoOuter',one(one(one(more,outer,''),unit,''),bill,''),[230]
    yield 'SelfShadow',one(two,'return self.n','effect @factor <- 4:UInt64; return self.n'),[460,460]
    for i,src in enumerate((both,more)):
        yield 'Reverse'+str(i),one(src,'(@factor, @audit)','(@audit, @factor)'),[230,1150+i]
        yield stop('UncoveredField'+str(i),cold(one(src,zero,'')))
        yield 'UncoveredFormal'+str(i),one(src,unit,''),None
        yield 'OnlyAudit'+str(i),one(src,outer,''),None
        yield stop('OnlyLocalAudit'+str(i),cold(one(src,inner,'')))
    leak=one(one(more,'(@factor, @audit)','(@factor)'),unit,'')
    yield stop('UncoveredReceiver',one(present(leak),bind,unit+bind),'action price:')


def earlier():
    exact='operand checking failed (code 186)'
    for tool in ('first','checked'):
        yield tool,'Sample',source,('4:5',read)
        yield tool,'Explicit',historical,[230,1150]
        yield tool,'Empty',one(historical,product,'self.n'),[115,115]
        no_list=one(historical,product,'self.n').replace(' from (@factor)','',1)
        yield tool,'Exact',no_list,('20:5',exact)
        yield tool,'Cold',cold(one(historical,inner,'')),('22:5',exact)
        legacy=one(historical,declaration,declaration+'\n'+audit.rstrip()).replace('(@factor)','(@factor, @audit)')
        expanded=one(one(legacy,inner,inner+zero),outer,outer+unit)
        yield tool,'Wider',expanded,[230,1150]
        yield tool,'ReadsBoth',one(expanded,product,product+' + @audit'),[230,1151]
        yield tool,'NoCustomerAudit',one(expanded,unit,''),None
    yield 'reference','Sample',source,('4:5',read)
    for tool in ('reference','trial'):
        yield tool,'Plain',plain,[230,1150]
        yield tool,'Nominal',nominal,[230,1150]
        yield tool,'NominalAmbient',one(nominal,inner,''),[1150,1150]
        yield tool,'NominalCold',cold(one(nominal,inner,'')),[]


def via(src,defs,expr):
    return one(one(src,'data Scale',defs+'\ndata Scale'),product,expr)


def propagation():
    # Ambient installations at both binding and call cannot change eligibility.
    ambient=one(two,'    action price:',unit+'    action price:')
    indirect='proc rate() -> UInt64 { return @audit }\nproc extra() -> UInt64 { return rate() }'
    expr=product+' + extra()'
    yield stop('Transitive',present(via(ambient,indirect,expr)),'action price:')
    yield 'Allowed',via(both,indirect,expr),[230,1151]
    yield 'Local',via(one(two,'{ return self.n','{ effect @audit <- 0:UInt64; return self.n'),
                      indirect,expr),[230,1150]
    family=(here.parent/'action-contracts/native/Family.cod').read_text()
    helper,number,flag=family.split(';\n',1)[1].split('proc observe')[0].replace('@trace','@audit').splitlines()
    for i,methods in enumerate(((number,flag),(flag,number))):
        defs='\n'.join((helper,*methods))
        expr='pick(self.n) * @factor'
        yield stop('Family'+str(i),present(via(ambient,defs,expr)),'action price:')
        yield 'FamilyWide'+str(i),via(both,defs,expr),[230,1150]
        local=one(two,'{ return self.n','{ effect @audit <- 0:UInt64; return self.n')
        yield 'FamilyCovered'+str(i),via(local,defs,expr),[230,1150]
        yield 'OtherFamily'+str(i),via(two,one(defs,'pick(value:bool)','check(value:bool)'),expr),[230,1150]


def identity():
    # Same ceiling at two distinct declarations. Make the client supply
    # factor and use a receiver with no requirements in either case.
    same=one(free,'cap Ordinary;','cap Ordinary with (@factor);')
    yield 'SameCeiling',same,[115,115]
    yield 'FieldIdentity',one(same,'with Pricing in G }','with Ordinary in G }'),('23:24',v.wrong)
    yield 'FormalIdentity',one(same,'with Pricing in G) ->','with Ordinary in G) ->'),('27:19',v.wrong)
    yield 'LaterDefinition',one(one(source,cap,''),'demo();',cap+'\ndemo();'),[230,1150]
    yield 'DirectEmpty',one(one(free,outer,''),bill,'    behave @print(price())\n'),None
    unused=one(source,cap,cap+'\ncap Extra with (@missing);')
    yield 'UnusedUnknown',unused,('6:17','name binding failed (code 1)')
    yield 'Unknown',one(source,cap,'cap Pricing with (@missing);'),('5:19','name binding failed (code 1)')
    yield 'Collision',one(source,cap,'type Pricing;\n'+cap),('6:5','name binding failed (code 5)')
    second=one(source,'g:Shop <- make region {}','g:Shop <- make region {};\n    own region h:Shop <- make region {}')
    yield 'OtherOwner',one(second,'in g = r','in h = r'),('23:5','operand checking failed (code 5)')
    yield 'Contextual',one(source,'return self.n','val cap <- self.n; return cap'),[230,1150]
    generic=one(source,'with Pricing in G) -> UInt64 ∀[const owner G]',
                'with M in G) -> UInt64 ∀[cap M, const owner G]')
    yield 'Generic',generic,('16:67','source read failed (code 24)')
    yield 'Export',one(source,'cap Ordinary;','export cap Ordinary;'),('4:12','source read failed (code 19)')
    unary=one(one(source,'Scale.(())()','Scale.(())(i:UInt64)'),product,product+' + i')
    unary=unary.replace('price:[->','price:[UInt64 ->').replace('price()','price(0:UInt64)')
    yield 'Unary',unary,('10:61','generic type instantiation is outside')
    # Two imports of the same declaration or two identically spelled declarations.
    folder=v.out/'trial'
    folder.mkdir(parents=True,exist_ok=True)
    for owner in ('Policy','Second'):
        (folder/(owner+'.cod')).write_text('export '+declaration+'\n')
    for mode in ('using symbol','symbol from'):
        for home in ('Policy','Second'):
            name=mode.split()[0]+home
            imports=f'using symbol "./../Policy.cod" @factor;\n{mode} "./../{home}.cod" @factor as @rate;'
            text=one(one(source,declaration,imports),'(@factor)','(@rate)')
            if home=='Policy':
                yield name,text,[230,1150]
            else:
                yield stop(name,text,'action price:')
