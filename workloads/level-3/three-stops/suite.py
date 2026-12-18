"""One catalog, three independent demands. The historical client has a second branch."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import os
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'nested-forwarding'))
import verify as v
from cases import one, inferred, end

control=(here/'__main__.cod').read_text()
catalog=(here/'Nested.cod').read_text()
prefix=[1,9,2,10,3]
prices=((119,75),(75,55))


def trace(live=55,market=75,selected=119):
    def amount(n):
        return [n,40,10*n+1]
    return prefix+[9,10]+amount(live)+[10]+amount(market)+amount(selected)


def stop(src,i):
    return src.split(('    effect @market','    effect @tier','    premium.price')[i])[0]+end


def replace_home(source,early):
    src=one(source,'        effect @market <- 1:', '        effect @market <- 0:')
    before='\n    effect @'+('market' if early else 'tier')+' <- 0:'
    return one(src,before,'\n    catalog.home = catalog.away;\n'+before)


def standard(src,early):
    before='    effect @tier <- 0:' if early else '    premium.price <-'
    return one(src,before,'    localRates.standard = localRates.special;\n'+before)


def schedules(src):
    for a,b,c,d in product((0,1),repeat=4):
        text=one(src,'@market <- 0:',f'@market <- {a}:')
        text=one(text,'@tier <- 0:',f'@tier <- {b}:')
        text=one(text,'        effect @market <- 1:',f'        effect @market <- {c}:')
        text=one(text,'        effect @tier <- 1:',f'        effect @tier <- {d}:')
        yield f'Codes{a}{b}{c}{d}',text,trace(prices[c][d],prices[a][d],prices[a][b])
    for i in range(3):
        early=stop(src,i)
        yield 'Stop'+str(i),early,prefix[:2*i+1]
        if i:
            symbol=('market','tier')[i-1]
            yield 'Missing'+symbol,one(early,f'    effect @{symbol} <- 0:UInt64;\n',''),None
    yield 'MissingUnits',one(src,'        effect @units <- 10:UInt64;\n',''),None
    for early in (True,False):
        text=replace_home(src,early)
        yield 'Home'+str(early),text,trace(55,55,75) if early and src==catalog else trace()
        if early and src==control:
            yield 'HandRepair',one(text,'{ localRates } else','{ otherRates } else'),trace(55,55,75)
        yield 'Rate'+str(early),standard(src,early),trace(selected=75 if early else 119)


def boundary(patched):
    short=catalog.split('data AddFee')[0]+'behave @print(1:UInt64);\n'
    yield 'Decl',short,[1] if patched else ('45:8',v.limit)
    yield 'Fields',short.split('proc (const Catalog')[0]+'behave @print(1:UInt64);\n',[1]
    yield 'Two',short.replace('[-> action[-> UInt64] from (@units, @print) in G] from (@tier, @print) in G',
                              '[-> UInt64] from (@tier, @print, @units) in G'),[1]
    if not patched:
        yield 'Nested',catalog,('45:8',v.limit)


def movement(src,width):
    src=one(src,'region Shop','array Growth[UInt64]:UInt8\nregion Shop')
    src=one(src,'make region {}',f'make region({width}:UInt64 -> ptr_bits) {{}}')
    return one(src,'    premium.price <-','    const ref pad = make Growth(1048576:UInt64,7:UInt8) in g;\n    premium.price <-')


def reproduce(tasks):
    tasks=list(tasks)
    assert len({(row[0],row[1]) for row in tasks})==len(tasks)
    with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
        print(Counter(pool.map(v.check,tasks)),3*len(tasks),'commands',flush=True)


def originals():
    for profile in ('first','checked','fixed'):
        for name,src,expected in [*schedules(control),*boundary(False)]:
            yield profile,name,src,expected


def direct(src):
    # Retain the market and tier selections without any join or fee.
    for line in ('live = join(join(chooseMarket)) >>= fee', 'fixedMarket = join(chooseQuote) >>= fee',
                 'fixedQuote = chosen >>= fee'):
        src=one(src,'    action '+line+';\n','')
    return src.split('    {{')[0]+'''    effect @units <- 10:UInt64;
    behave @print(chosen())
'''+end


def stage_error(layer,fire=True,cleanup=False):
    # Three different checked departures on one graph.
    code='using "std:exceptions" Exception;\n'
    for kind in ('Market','Tier','Amount'):
        code+=f'data {kind}Error <: Exception {{ n:UInt64 }}\n'
    code+=catalog.replace(' from (@market, @print)', ' throwing MarketError from (@market, @print)')
    code=code.replace(' from (@tier, @print)', ' throwing TierError from (@tier, @print)')
    code=code.replace(' from (@units, @print)', ' throwing AmountError from (@units, @print)')
    for i,(kind,site) in enumerate(zip(('Market','Tier','Amount'),('return @market','return @tier','return self.price'))):
        raises=f'if ({str(fire and i==layer).lower()}) {{ throw {kind}Error {{ n <- {66+i}:UInt64 }} }}'
        code=one(code,site,f'defer {{ behave @print({20+i}:UInt64) }};\n    {raises};\n    '+site)
    if cleanup:
        code=one(code,'using "std:exceptions" Exception;', '''using "std:exceptions" { Exception, UnhandledDeferError, IndexOutOfBoundsError };
array Words[UInt64]:UInt64
proc finish() -> void { const ref words = make Words(1:UInt64,0:UInt64); words[1:UInt64]:void }''')
        # The quote was prepared, but the method has not delivered it yet.
        code=one(code,'in G where [const owner G] {\n    if (code == 0:UInt64) { return self.standard }',
                 '''in G where [const owner G] {
    defer { behave @print(31:UInt64); finish() };
    if (code == 0:UInt64) { return self.standard }''')
    return code


def failure(layer,fire=True,cleanup=False,live=False,omit=None,until=3):
    src=stage_error(layer,fire,cleanup)
    top=src.split('    effect @market <-')[0]
    if live:
        body='''    effect @market <- 0:UInt64;
    effect @tier <- 0:UInt64;
    effect @units <- 10:UInt64;
    (pending <- live()):void
'''
    else:
        body='''    effect @market <- 0:UInt64;
    action chooseQuote = chooseMarket();
    behave @print(2:UInt64);
'''
        if until>=2:
            body+='''    effect @tier <- 0:UInt64;
    action chosen = chooseQuote();
    behave @print(3:UInt64);
'''
        if until>=3:
            body+='''    effect @units <- 10:UInt64;
    (pending <- chosen()):void
'''
    catches=''.join(f' catch (err{i}:const {kind}Error) {{ behave @print(err{i}.n) }}'
                    for i,kind in enumerate(('Market','Tier','Amount')[:until]) if omit!=i)
    if cleanup:
        catches+=' catch (oops:const UnhandledDeferError) { behave @print(91:UInt64) } catch (err:const IndexOutOfBoundsError) { behave @print(90:UInt64) }'
    return top+'    val pending <- 41:UInt64;\n    try {\n'+body+'    }'+catches+';\n    behave @print(pending)\n'+end


def only(which, m,t,n):
    # Vary the remaining inputs independently for each public stop.
    head=catalog.split('    effect @market <- 0:')[0]
    if which!='live':
        head+='''    effect @market <- 0:UInt64;
    action chooseQuote = chooseMarket();
    action fixedMarket = join(chooseQuote) >>= fee;
    behave @print(2:UInt64);
'''
    if which=='fixedQuote':
        head+='''    effect @tier <- 0:UInt64;
    action chosen = chooseQuote();
    action fixedQuote = chosen >>= fee;
    behave @print(3:UInt64);
    premium.price <- 119:UInt64;
'''
    for symbol,flag,value in [('market',m,1),('tier',t,1),('units',n,10)]:
        if flag: head+=f'    effect @{symbol} <- {value}:UInt64;\n'
    return head+f'    behave @print({which}())\n'+end


def requirements():
    for i,which in enumerate(('live','fixedMarket','fixedQuote')):
        for flags in product((0,1),repeat=3-i):
            m,t,n=(0,)*i+flags
            expected=(prefix[:1]+trace()[5:10],prefix[:3]+trace()[10:14],prefix+trace()[14:])[i]
            yield f'{which}{m}{t}{n}',only(which,m,t,n),expected if all(flags) else None


def stage_clients():
    for name,code,want in [*boundary(True),*schedules(catalog),*requirements()]:
        yield name,code,want
    yield 'Unjoined',direct(catalog),prefix+[119,1190]
    for width in (32,64):
        yield 'Moved'+str(width),movement(catalog,width),trace()


def publication(fail):
    src=failure(1,False,True)
    src=''.join(line for line in src.splitlines(keepends=True) if '    effect @' not in line)
    src=one(src,'proc demo() -> void {','''proc demo() -> void {
    effect @market <- 0:UInt64;
    effect @tier <- 0:UInt64;
    effect @units <- 10:UInt64;''')
    src=one(src,'    val pending','    action receipt = localRates.special;\n    val pending')
    src=one(src,'action chosen = chooseQuote();','receipt = chooseQuote();')
    src=one(src,'pending <- chosen()','pending <- receipt()')
    src=one(src,'    behave @print(pending)','''    behave @print(pending);
    try { behave @print(receipt()) } catch (bad:const AmountError) { behave @print(bad.n) }''')
    return src if fail else one(src,'; finish()','')


def joined(m,t,n,invoke=True):
    code=catalog.split('    action live')[0]+'''    action pair = join(chooseMarket);
    behave @print(1:UInt64);
'''
    for flag,name in [(m,'market'),(t,'tier')]:
        if flag:code+=f'    effect @{name} <- 0:UInt64;\n'
    code+='    action saved = pair();\n    behave @print(3:UInt64);\n'
    if n:code+='    effect @units <- 10:UInt64;\n'
    if invoke:code+='    behave @print(saved())\n'
    return code+end


def departures():
    for i in range(3):
        for depth in (1,2,3):
            expected=[1,9,20,2,10,21,3,115,22]
            if i<depth: expected=expected[:3*(i+1)]+[66+i,41]
            else: expected=expected[:3*depth+1]+[41]
            yield f'Fail{i}Stop{depth}',failure(i,until=depth),expected
        yield f'LiveThrow{i}',failure(i,live=True),[1,9,20,10,21,115,22][:3+2*i]+[66+i,41]
        yield f'Unhandled{i}',failure(i,omit=i),(('89:26','92:21','95:17')[i],v.fault)
        yield f'LiveUnhandled{i}',failure(i,live=True,omit=i),('91:17',v.fault)
    yield 'Pass',failure(1,False),[1,9,20,2,10,21,3,115,22,1150]
    yield 'PassLive',failure(1,False,live=True),[1,9,20,10,21,115,22,40,1151]
    yield 'Cleanup',failure(1,False,True),[1,9,20,2,10,21,31,91,41]
    yield 'CleanupLive',failure(1,False,True,True),[1,9,20,10,21,31,91,41]
    yield 'Publish',publication(False),[1,9,20,2,10,21,31,3,115,22,1150,115,22,1150]
    yield 'Cancel',publication(True),[1,9,20,2,10,21,31,91,41,75,22,750]
    src=inferred(failure(0,False))
    for label,was,to,site in (
        ('Inner','throwing AmountError in G] throwing TierError','in G] throwing TierError','56:29'),
        ('Middle','throwing TierError in G ∀','in G ∀','56:29'),
        ('Field','action home:[-> action[-> UInt64] throwing AmountError in G] throwing TierError',
         'action home:[-> action[-> UInt64] throwing AmountError in G]','79:25')):
        assert was in src
        yield 'Erase'+label,src.replace(was,to,1),(site,v.wrong)


def marked():
    # Observe both operations of each bind, including methods returning a selection.
    a=one(catalog,'    if (code == 0:UInt64) { return self.home }',
          '    behave @print(11:UInt64);\n    if (code == 0:UInt64) { return self.home }')
    return one(a,'    if (code == 0:UInt64) { return self.standard }',
               '    behave @print(12:UInt64);\n    if (code == 0:UInt64) { return self.standard }')


def comparison():
    yield from stage_clients()
    yield from departures()
    yield 'WrongOwner',one(catalog,'    const ref catalog = make Catalog in g',
        '    own region h:Shop <- make region {};\n    const ref catalog = make Catalog in h'),('70:25',v.owner)
    counts=[1,9,11,2,10,12,3,9,11,10,12,55,40,551,10,12,75,40,751,119,40,1191]
    for i in range(3):
        yield f'MarkedStop{i}',stop(marked(),i),counts[:1+3*i]
    yield 'Marked',marked(),counts
    yield 'JoinStop',joined(1,1,0,False),[1,9,10,3]
    for m,t,n in product((0,1),repeat=3):
        yield f'Join{m}{t}{n}',joined(m,t,n),[1,9,10,3,115,1150] if m and t and n else None
    yield 'Named',one(catalog,'    action live = join(join(chooseMarket))',
        '    action pair = join(chooseMarket);\n    action live = join(pair)'),trace()


def trials():
    for name,text,want in comparison():
        yield 'trial',name,inferred(text),want


def scope_limits():
    # The same stop exists on an ordinary procedure with no action types.
    span=(here/'Scope.cod').read_text()
    again=one(span,'    try { behave @print(amount()) }',
              '    effect @units <- 2:UInt64;\n    try { behave @print(amount()) }')
    for profile in ('first','checked','fixed','trial'):
        yield profile,'OuterSupply',span,('13:1',v.need)
        yield profile,'FreshSupply',again,[1,2]
    early=publication(True)
    late=early
    for symbol in ('market','tier'):
        binding=f'    effect @{symbol} <- 0:UInt64;\n'
        late=one(late,binding,'')
        late=one(late,'    action chooseQuote = chooseMarket();',binding+'    action chooseQuote = chooseMarket();')
    yield 'trial','TwoScopes',inferred(late),None
    late=one(late,'    try { behave @print(receipt()) }',
             '    effect @units <- 2:UInt64;\n    try { behave @print(receipt()) }')
    yield 'trial','SecondSupply',inferred(late),[1,9,20,2,10,21,31,91,41,75,22,150]


if __name__=='__main__':
    reproduce(originals())
    reproduce(trials())
    reproduce(scope_limits())
