"""Materialize the #31 client and vary one declaration or consumer at a time."""
from itertools import product
from pathlib import Path
import re

here = Path(__file__).resolve().parent
market = (here/'Market.cod').read_text()
empty = (here/'Empty.cod').read_text()
relay = (here/'Relay.inc').read_text()+'\n'
end = '}\ndemo();\n'
select_in = '''proc selectIn(route:const ReadMarket in G, catalog:const Catalog in G, code:UInt64)
    -> action[-> UInt64] from (@tier, @print, @units) in G where [owner G] {
    effect @market <- code;
    action chooseMarket = route >>= catalog;
    return chooseMarket()
}

'''
choose = '    action chooseMarket = route >>= catalog;'
pick = '''    action chosen = chooseMarket();
    action saved = chosen >>= fee;
    behave @print(2:UInt64);
'''
shadow = '''    {{
        effect @market <- 1:UInt64;
        effect @tier <- 0:UInt64;
        effect @units <- 10:UInt64;
        behave @print(live());
        behave @print(saved())
    }}
'''


def one(text, old, new):
    assert text.count(old)==1,old
    return text.replace(old,new)


def quote(m,t,n,price=115):
    unit = price if m==t else 75
    return [10,unit,40,unit*n+1]


def trace(first=0,other=1,price=115):
    return ([1,9,2]+quote(first,0,10)+quote(first,1,2)+[9]+quote(other,0,10,price)
            +quote(first,0,10,price)+[9]+quote(first,0,10,price))


def wrap(expr,depth):
    return 'keep('*depth+expr+')'*depth


def helpers(code):
    return one(code,'proc demo()',relay+'proc demo()')


def through(code,depth=1):
    if depth==0:
        return code
    return helpers(code.replace(choose, '    action plan = route >>= catalog;\n    action chooseMarket = '+wrap('plan',depth)+';'))


def inline(code,which='both',typed=False):
    for label,source in [('home','localRates'),('away','otherRates')]:
        if which in ('both',label):
            code=one(code,f'prepare(source, {source})', f'join(source >>= {source})')
        if typed:
            code=one(code,f'action {label} = ',f'action {label}:[-> UInt64] from (@tier, @print, @units) in g = ')
    return code


def helper(code):
    return one(code,'action chooseQuote = source >>= rates;\n    return join(chooseQuote)','return join(source >>= rates)')


def ignore(depth=0):
    prefix=market.split('    # Execute just')[0]
    prefix=helpers(prefix) if depth else one(prefix,'proc demo()',relay.split('proc keep')[0]+'proc demo()')
    return prefix+'    behave @print(ignore('+wrap('chooseMarket',depth)+'))\n'+end


def unused():
    return one(ignore(1),'behave @print(ignore(keep(chooseMarket)))','action cold = keep(chooseMarket);')


def inferred(code):
    return re.sub(r' from (?:\(@[^)]+\)|[FH])','',code.replace('where [','∀[')).replace('X, Y, F, H, const','X, Y, const')


def exchange(body):
    return body.replace('@market','@temporary').replace('@tier','@market').replace('@temporary','@tier')


def supplies(m,t,n=None):
    return ''.join(f'    effect @{name} <- {value}:UInt64;\n'
                   for name,value in zip(('market','tier','units'),(m,t,n)) if value is not None)


def stages(depth, swapped):
    head, tail = market.split('region Shop {}')
    definitions, client = tail.split('proc demo()')
    change = exchange if swapped else lambda text: text
    head += 'region Shop {}'+change(definitions)
    client = 'proc demo()'+client.split('    # Execute just')[0]
    prefix = through(head+client,depth)
    for m,t,n in product((0,1),(0,1),(2,10)):
        yield f'Live{m}{t}{n}',prefix+supplies(m,t,n)+'    behave @print(live())\n'+end,[1,9]+quote(m,t,n)
    for index,(m,t) in enumerate(product((None,0),repeat=2)):
        key = t if swapped else m
        yield 'Stop'+str(index),prefix+supplies(m,t)+pick+end, None if key is None else [1,9,2]
    saved = int(swapped)
    yield 'Shadow',prefix+supplies(0,0)+pick+shadow+end,[1,9,2,9]+quote(1,0,10)+quote(saved,0,10)
    start = through(head+change(select_in)+client,depth)
    start += pick.replace('chooseMarket()', 'selectIn(route, catalog, 0:UInt64)')
    for index,(m,t,n) in enumerate(product((None,1),(None,0),(None,10))):
        needed = m if swapped else t
        result = None if n is None or needed is None else [1,9,2]+quote(saved,0,10)
        yield 'After'+str(index),start+supplies(m,t,n)+'    behave @print(saved())\n'+end,result


def original():
    yield 'Composed',market.split('    # Execute just')[0]+end,[1]
    first = market.split('    # The saved plan still')[0]+end
    yield 'Selected',first,[1,9,2]
    for m,n in product((0,1),repeat=2):
        text = one(market,'\n    effect @market <- 0:',f'\n    effect @market <- {m}:')
        text = one(text,'\n        effect @market <- 1:',f'\n        effect @market <- {n}:')
        yield f'Markets{m}{n}',text,trace(m,n)
    yield 'Mutation',one(market,'    # Identical supplies','    premium.price <- 119:UInt64;\n    # Identical supplies'),trace(price=119)
    scoped = one(market.split('    # Identical supplies')[0]+end,'proc demo()',select_in+'proc demo()')
    for m in (0,1):
        text = one(scoped,'    effect @market <- 0:UInt64;\n    action chosen = chooseMarket();',
                   f'    action chosen = selectIn(route, catalog, {m}:UInt64);')
        yield f'Expired{m}',text,[1,9,2]+quote(m,0,10)+quote(m,1,2)
    for name,src,val in [('market',first,'0:UInt64'),('tier',market,'code'),('units',market,'count')]:
        yield 'Missing'+name,one(src,f'\n    effect @{name} <- {val};\n','\n'),None
    yield 'Ignore',ignore(),[1,7]
    yield 'Return',ignore(1),[1,7]
    yield 'Inline',inline(market),trace()


def move(depth,width):
    text = one(through(market,depth),'region Shop','array Growth[UInt64]:UInt8\nregion Shop')
    text = one(text,'make region {}',f'make region({width}:UInt64 -> ptr_bits) {{}}')
    return one(text,'    # The saved plan still','''    const ref pad = make Growth(1048576:UInt64,7:UInt8) in g;
    (premium.price <- 119:UInt64):void;
    # The saved plan still''')


def escape(depth):
    text = one(through(market,depth),'proc demo() -> void',
               'proc demo(anchor:const Quote in R) -> action[-> UInt64] from (@tier, @print, @units) in R where [const owner R]')
    return text.split('    action saved =')[0]+'    return chosen\n}\n'


# The fault clients call saved directly. They omit the unused order wrapper,
# whose own scalar signature does not handle a throwing work parameter.
def failure(place,depth=1,handle=True,endat=False,fire=True):
    code = market.split('    # Execute just')[0]
    prefix='''using "std:exceptions" Exception;
data Check <: Exception { n:UInt64 }
'''
    if place=='outer':
        code=code.replace('from (@market, @print)', 'throwing Check from (@market, @print)')
        site='return @market'
    else:
        code=code.replace('from (@tier, @print, @units)','throwing Check from (@tier, @print, @units)')
        if place=='tier':
            code=code.replace('from (@tier, @print)', 'throwing Check from (@tier, @print)')
            site='return @tier'
        else:
            code=code.replace('from (@units, @print)','throwing Check from (@units, @print)')
            site='return self.price'
    code=code[:code.index('proc order(')]+code[code.index('proc demo('):]
    code=code.replace(site,'''defer { behave @print(33:UInt64) };
    if ('''+('true' if fire else 'false')+''') { throw Check { n <- 77:UInt64 } };
    '''+site)
    code=through(prefix+code,depth)
    if endat: code=code.replace('    action live = join(chooseMarket) >>= fee;\n','')
    inner='''    action chosen = chooseMarket();
    action saved = chosen >>= fee;
    behave @print(2:UInt64);
'''
    if not endat:inner+='''    effect @tier <- 0:UInt64;
    effect @units <- 10:UInt64;
    (pending <- saved()):void;
'''
    code+='''    effect @market <- 0:UInt64;
    val pending <- 41:UInt64;
'''
    if handle:code+='    try {\n'+inner+'    } catch (bad:const Check) { behave @print(bad.n) };\n'
    else:code+=inner
    return code+'    behave @print(pending)\n'+end


def two_faults(fire):
    text = one(failure('units',2,False,True),'data Check <:','data MarketError <: Exception { n:UInt64 }\ndata Check <:')
    text = one(text,'from (@market, @print)','throwing MarketError from (@market, @print)')
    text = one(text,'    return @market','''    defer { behave @print(22:UInt64) };
    if ('''+('true' if fire else 'false')+''') { throw MarketError { n <- 66:UInt64 } };
    return @market''')
    text = one(text,'    action chosen = chooseMarket();','    try {\n    action chosen = chooseMarket();')
    return one(text,'    behave @print(pending)','''    effect @tier <- 0:UInt64;
    effect @units <- 10:UInt64;
    (pending <- saved()):void
    } catch (marketError:const MarketError) { behave @print(marketError.n) }
    catch (amountError:const Check) { behave @print(amountError.n) };
    behave @print(pending)''')


def named_pair(code):
    second = one(through(code,1),'keep(plan);','keep(plan);\n    action again = keep(chooseMarket);')
    return one(one(second,'join(chooseMarket) >>= fee','join(again) >>= fee'),
               'action chosen = chooseMarket()', 'action chosen = again()')


def shifted(code):
    return one(code,'-> action[-> action[-> A] throwing X from F in G] throwing Y from H',
               '-> action[-> action[-> A] throwing X from H in G] throwing Y from F')


def direct_plan():
    return one(through(market,1),'    action plan = route >>= catalog;\n    action chooseMarket = keep(plan);',
               '    action chooseMarket = keep(route >>= catalog);')


def extra_depth():
    declaration = '''proc third(action x:[-> action[-> action[-> UInt64] from (@tier, @print, @units) in G] from (@market, @print) in G] in G) -> UInt64 where [const owner G] { return 7:UInt64 }
'''
    return one(market,'proc demo()',declaration+'proc demo()')


def live_only(depth,swapped):
    head,tail=market.split('region Shop {}')
    definitions,client=tail.split('proc demo()')
    if swapped:
        definitions=exchange(definitions)
    text=head+'region Shop {}'+definitions+'proc demo()'+client.split('    # Execute just')[0]
    for i,(m,t,n) in enumerate(product((None,0),(None,1),(None,10))):
        code=through(text,depth)+supplies(m,t,n)+'    behave @print(live())\n'+end
        answer=None if None in (m,t,n) else [1,9]+quote(m,t,n)
        yield f'LiveOnly{depth}{int(swapped)}{i}',code,answer
