"""Build the historical and private callers and compute independent leaf observations."""
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'cap-invocation'))
from orders import v, one, stops

estimate=(here/'Estimate.cod').read_text()
invoice=(here/'Invoice.cod').read_text()
depths=(0,1,2,3,4,8,16,32,64)
first='        effect @units <- 3:UInt64;\n'
second='    effect @units <- 5:UInt64;\n'
customer='    effect @units <- 11:UInt64;\n'
announce='    behave @print(1:UInt64)'
replace='    cart.head = bundle(2:UInt64, y, y);'
edits='    a.rate <- 13:UInt64;'
method='proc (const Estimate in G).(())() -> UInt64'
price='action test:[-> UInt64] with Price'
header='proc charge(action p:[-> UInt64] with M in G) -> UInt64 ∀[cap M, const owner G]'


def legacy(text):
    # Convert the source declarations and use the installed direct outer call.
    text=text.replace('cap Ordinary;\n','').replace('cap Price with (@units);\n','')
    for prefix in ('const proc Product.(())() -> UInt64','proc (const Bundle in G).(())() -> UInt64'):
        text=one(text,prefix,prefix+' from (@units)')
    if price in text:
        text=one(text,method,method+' from (@units)')
    return (text.replace('with Price','from (@units)').replace('with M in G','from (@units) in G')
            .replace(' with Ordinary','').replace('∀[cap M, ','where [').replace('∀[','where [')
            .replace('charge(test)','test()'))


def present(form='Ordinary',local='both',supply='none',text=estimate):
    text=one(text,'with Ordinary in g','with '+form+' in g')
    if local=='early':
        text=one(one(text,second,''),'    val first <-',second+'    val first <-')
    if local in ('five','neither'):
        text=one(text,first,'')
    if local in ('three','neither'):
        text=one(text,second,'')
    if supply=='early':
        text=one(text,'    const ref pair =',customer+'    const ref pair =')
    elif supply=='late':
        text=one(text,announce,customer+announce)
    elif supply=='expired':
        text=one(text,'    const ref pair =','    {{\n'+customer+'    }};\n    const ref pair =')
    else:
        assert supply=='none'
    return text


def at_depth(text,n):
    return one(text,'demo(2:UInt64);',f'demo({n}:UInt64);')


def cold(text):
    return text.split(announce)[0]+announce+'\n}\n'+text.split('\n')[-2]+'\n'


def trace(text):
    return one(text,'return self.rate','behave @print(@units); return self.rate')


def growth(text,width):
    text=one(text,'region Shop','array Growth[UInt64]:UInt8\nregion Shop')
    text=one(text,'make region {}',f'make region({width}:UInt64 -> ptr_bits) {{}}')
    return one(text,edits,'    const ref pad = make Growth(1048576:UInt64,7:UInt8) in g;\n'+edits)


def receipt(n,units,edited):
    # In written construction order the inherited subtree keeps A at
    # the left edge and adds one B at every layer. Only the final leaf
    # uses the incoming quantity.
    a,b=(13,17) if edited else (7,11)
    visits=[*range(2,n+2),units]
    return visits,a*visits[0]+b*sum(visits[1:])


def amounts(n=2,local='both',traced=False):
    result=[1]
    for edited in (False,True):
        total=0
        for units in (11 if local in ('five','neither') else 3,
                      11 if local in ('three','neither') else 5):
            visits,value=receipt(n,units,edited)
            if traced:
                result.extend(visits)
            total+=value
        result.append(total)
    return result


def prices(n=2,traced=False,twice=False):
    result=[1]
    for units,edited in [(5,False),(9,False),(5,False),(5,True)]:
        visits,value=receipt(n,units,edited)
        if traced:
            result.extend(visits)
        result.append(value)
    if twice:
        left,a=receipt(n,3,True)
        right,b=receipt(n,5,True)
        return result+(left+right if traced else [])+[a+b]
    return result+([2,5] if traced else [])+[119]


def twice(text):
    return one(text,replace,'    cart.head = bundle(3:UInt64, invoice, invoice);')


def surrounding(text):
    original='''    {{
        effect @units <- self.fixed;
        base <- charge(self.included)
    }};'''
    return one(text,original,'''    effect @units <- self.fixed;
    base <- charge(self.included);''')


def expired(text):
    return one(text,second+'    behave @print(charge(invoice));\n','')


def direct_return(text):
    start=text.index('    action result:')
    return text[:start]+'    return next'+text[text.index('\n}',start):]


def accumulator(text):
    start=text.index('    const ref cart =')
    decl=text[text.index('action head:'):].split(' }')[0].replace(' in G',' in g')
    return (text[:start]+'    '+decl+' = a;\n'+text[text.index('    val i <-',start):]).replace('cart.head','head')


def separate(text):
    helper='proc run(action p:[-> UInt64] in G) -> UInt64 where [const owner G] {\n    return p()\n}\n'
    return one(text,'proc demo',helper+'proc demo').replace('test()','run(test)')


def fixed(text):
    # Specialize only the declarations for the cost comparison.
    text=one(text,header,header.replace('with M','with Price').replace('cap M, ',''))
    if 'with Ordinary in g' in text:
        direct='proc run(action p:[-> UInt64] with Ordinary in G) -> UInt64 ∀[const owner G] { return p() }\n'
        text=one(text,'proc demo',direct+'proc demo').replace('charge(test)','run(test)')
    return text


def line(text,token):
    return str(text.split(token)[0].count('\n')+1)


def schedules(convert):
    for name,text,predict in (('Invoice',invoice,prices),('Estimate',estimate,amounts)):
        body=convert(text)
        for n in depths:
            src=at_depth(body,n)
            yield name+str(n),src,predict(n)
            yield name+'Trace'+str(n),trace(src),predict(n,traced=True)
            yield name+'Cold'+str(n),trace(cold(src)),[1]
    for n in (0,2,64):
        src=at_depth(convert(twice(invoice)),n)
        yield 'Twice'+str(n),trace(src),prices(n,True,True)
    yield 'Restored',convert(expired(invoice)),None
    yield 'Surround',convert(surrounding(invoice)),[1,69,69,69,111,68]


def admission(installed):
    convert=legacy if installed else lambda text:text
    for form in ('Ordinary','Price'):
        for local in ('both','five','three','neither','early'):
            missing=form=='Ordinary' and local in ('three','five','neither')
            for supply in ('none','early','late','expired'):
                name=form+local.title()+supply.title()
                text=convert(present(form,local,supply))
                for used in (True,False):
                    src=text if used else cold(text)
                    if missing:
                        if installed:
                            # A missing supply at startup can mask the
                            # independent empty-list contract violation.
                            want=None if used and supply in ('none','expired') else (line(src,method)+':1',v.need)
                        else:
                            want=(line(src,'action test:')+':5','the receiver requires a symbol outside the declared cap')
                    elif not used:
                        want=[1]
                    elif form=='Price' and supply in ('none','expired'):
                        want=None
                    else:
                        want=amounts(local=local)
                    yield name+('Hot' if used else 'Cold'),src,want
            if not missing:
                text=convert(present(form,local,'early'))
                yield form+local.title()+'Trace',trace(text),amounts(local=local,traced=True)


def historical():
    for profile in ('first','checked'):
        for name,text in [('DraftInvoice',invoice),('DraftEstimate',estimate)]:
            yield profile,name,text,('4:5','source read failed (code 25)')
        for name,text,want in [*schedules(legacy),*admission(True)]:
            yield profile,name,text,want
        yield profile,'Separate',separate(legacy(estimate)),('65:19',v.limit)
        yield profile,'DirectReturn',direct_return(legacy(invoice)),('32:5','operand checking failed (code 186)')
        yield profile,'Local',accumulator(legacy(invoice)),('44:9','operand checking failed (code 7)')


def marked(text):
    text=one(text,'    return p()','    behave @print(90:UInt64);\n    return p()')
    text=one(text,'    val base <-','    behave @print(92:UInt64);\n    val base <-')
    return trace(one(text,'    val first <-','    behave @print(91:UInt64);\n    val first <-'))


def entries(n,first_count=3,last_count=5,outer=True):
    # The outer action enters Estimate once for each pair of totals.
    result=[1]
    for edited in (False,True):
        if outer:result.append(90)
        result.append(91)
        subtotal=0
        for units in (first_count,last_count):
            visits,value=receipt(n,units,edited)
            result.extend([90,92]*n)
            for visit in visits:
                result.extend([90,visit])
            subtotal+=value
        result.append(subtotal)
    return result


def extra():
    for n in (0,2,64):
        text=marked(at_depth(estimate,n))
        yield f'Enter{n}',text,entries(n)
        yield f'Build{n}',cold(text),[1]
        yield f'Direct{n}',text.replace('charge(test)','test()'),entries(n,outer=False)
    for local,a,b in (('both',3,5),('early',3,5),('three',3,11),('five',11,5),('neither',11,11)):
        text=present('Price',local,'early')
        yield 'Priced'+local,marked(text),entries(2,a,b)
    samples=(2,0,3,1,64,2)
    for name,body,predict in [('Orders',invoice,prices),('Estimates',estimate,amounts)]:
        text=one(body,'demo(2:UInt64);','\n'.join(f'demo({n}:UInt64);' for n in samples))
        yield name,text,[v for n in samples for v in predict(n)]
    # Exchange the selected subtree at the call of the factory, and
    # prove that a later read of Cart sees the replacement.
    yield 'Fresh',one(estimate,'{ invoice = invoice }','{ invoice = cart.head }'),[1,132,204]
    yield 'SecondProduct',one(estimate,'head = x','head = y'),[1,198,306]
    # Consume one selection twice under distinct scopes with a customer
    # quantity that is also observable after the nested calls return.
    text=present('Price','early','early')
    yield 'Customer',one(text,'    behave @print(charge(test))\n',
                         '    behave @print(charge(test));\n    behave @print(@units)\n'),[1,182,290,11]
    yield 'ColdPrice',cold(present('Price','neither')),[1]
    # Expire the supply between calls, or supply only the final call.
    priced=present('Price')
    call='    behave @print(charge(test))'
    yield 'FirstOnly',one(priced,call+';','    {{\n'+customer+call+'\n    }};'),None
    yield 'SecondOnly',one(priced,edits,customer+edits),None
    # Present a fresh Bundle as well as the Price result used by the factory.
    item='    action spare:[-> UInt64] with Ordinary in G = next;\n'
    spare=one(estimate,'    action result:',item+'    action result:')
    yield 'Spare',spare,(line(spare,'action spare:')+':5','the receiver requires a symbol outside the declared cap')
    yield 'SpareBoth',surrounding(spare),[1,138,222]
    # The same local charge handles an empty estimate and a priced
    # product in one expression sequence, in either order.
    for i,args in enumerate((('x','test'),('test','x'))):
        left,right=(f'    behave @print(charge({a}))' for a in args)
        before=[77,182] if i==0 else [182,77]
        after=[143,290] if i==0 else [290,143]
        text=estimate.replace(call,left+';\n'+right)
        yield f'Local{i}',one(text,announce,customer+announce),[1,*before,*after]
        yield f'LocalMissing{i}',text,None
    # Print the two saved answers without invoking either child again.
    split='''val last <- charge(self.invoice);
    behave @print(first);
    behave @print(last);
    return first + last'''
    for local,expected in (
            ('both',[1,80,102,182,128,162,290]),
            ('early',[1,80,102,182,128,162,290]),
            ('five',[1,168,102,270,264,162,426]),
            ('three',[1,80,168,248,128,264,392])):
        src=present('Price',local,'early') if local in ('three','five') else present(local=local)
        yield 'Split'+local,one(src,'return first + charge(self.invoice)',split),expected
    # No local nine may survive its own extent. Preserve the customer's
    # earlier eleven when reusing exactly the same selected Estimate.
    repeat='''    behave @print(charge(test));
    {{
        effect @units <- 9:UInt64;
        behave @print(charge(test))
    }};
    behave @print(charge(test));'''
    src=present('Price','five','early')
    yield 'Repeat',one(src,call+';',repeat),[1,270,248,270,426]
