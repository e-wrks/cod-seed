"""Caller edits for comparing evaluation with explicit callback transfer."""
from itertools import product
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'cap-handler'))
from handlers import one, v, stops, site

draft=(here/'Fallback.cod').read_text()
earlier=(here/'Earlier.cod').read_text()
reduced=(here/'Reduced.cod').read_text()
outer='    effect @token <- 5:UInt64;\n'
install='    effect @token <- 9:UInt64;\n'
call='return nextStep(9:UInt64)'
boundary='    return attempt('
start='    behave @print(attempt('
end='\n}\ndemo();\n'
cleanup='defer { behave @print(20:UInt64 + @token) }'
cancel=cleanup[:-2]+'; if (@token == 9:UInt64) { return 42:UInt64 } }'
quote='return @token }'


def supply(src,n):
    return one(src,outer,'' if n is None else outer.replace('5:',f'{n}:'))


def returning(src,tail):
    return src if tail else one(src,'effect return nextStep(at)','return nextStep(at)')


def split(src):
    src=one(src,'    const ref b = make Replacement in g {};',
            '    own region f:Grammar <- make region {};\n    const ref b = make Replacement in f {};')
    return one(src,' in g = b;',' in f = b;')


def constant(src,empty=False):
    src=one(src,quote,'return 3:UInt64 }')
    if empty:
        if 'cap Reader' in src:
            src=one(src,'cap Reader','cap Empty;\ncap Reader')
            src=one(src,'with NeedsToken in g','with Empty in g')
        else:
            src=src.replace(' from (@token)','')
    return src


def cold(src):
    return src[:src.index(start)]+'    behave @print(7:UInt64)'+end


def receipt(tail,n=5,bonus=0,cancelled=False):
    # The callback argument is always nine. Only the incoming value
    # when Replacement runs can be affected by the outer supply.
    if cancelled:
        return [20,0]+([29,42] if tail else [30,29,42])
    return [20,0]+([29,30,900+n+bonus] if tail else [30,29,909+bonus])


def schedule(src):
    for tail,n,bonus,stop,other in product((False,True),(5,8),(0,7),(False,True),(False,True)):
        text=supply(returning(src,tail),n)
        if bonus:text=one(text,quote,'return @token + 7:UInt64 }')
        if stop:text=one(text,cleanup,cancel)
        if other:text=split(text)
        label='Transfer' if tail else 'Return'
        yield f'{label}{n}Add{bonus}C{int(stop)}F{int(other)}',text,receipt(tail,n,bonus,stop)


def absent(src):
    return site(src,'demo();'),v.need


def no_outer(src,admit):
    for tail in (False,True):
        text=supply(returning(src,tail),None)
        prefix='Tail' if tail else 'Ordinary'
        for name,body in [('Original',text),('Independent',split(text)),('SameNeed',constant(text)),
                          ('Cancel',one(text,cleanup,cancel))]:
            if tail or not admit:
                want=absent(body)
            elif name=='SameNeed':
                want=[20,0,30,29,903]
            else:
                want=receipt(False,cancelled=name=='Cancel')
            yield prefix+name,body,want
        for name,body in [('NoCall',one(text,' + q()',' + 3:UInt64')),('Empty',constant(text,True))]:
            want=[20,0]+([29,30,903] if tail else [30,29,903])
            if name=='Empty' and src==earlier:
                want=('32:46',v.limit)
            yield prefix+name,body,want
        yield prefix+'Cold',cold(text),[7]


def branch(kind,mode):
    src=one(reduced,'-> UInt64) -> UInt64','-> UInt64, mode:UInt64) -> UInt64')
    src=one(src,'}})','}}, '+str(mode)+':UInt64)')
    arm='    if (mode == 1:UInt64) { '+('effect ' if kind=='Transfer' else '')+'return nextStep(1:UInt64) };\n'
    point=install if kind=='Before' else '    '+call
    return one(src,point,arm+point)


def smaller(admit):
    after='    '+call
    for label,src,expected,covered in [
            ('Direct',reduced,909,True),
            ('Renamed',reduced.replace('nextStep','retry'),909,True),
            ('Tail',one(reduced,call,'effect '+call),905,False),
            ('Twice',one(reduced,after,'    nextStep(1:UInt64):void;\n'+after),909,True),
            ('Before',one(reduced,install,'    nextStep(1:UInt64):void;\n'+install),909,False),
            *((kind+str(mode),branch(kind,mode),
               909 if not mode else (109 if kind=='Covered' else 105),kind=='Covered')
              for kind,mode in product(('Before','Covered','Transfer'),(0,1)))]:
        yield 'Reduced'+label,src,[expected] if admit and covered else (site(src,'demo());'),v.need)
        yield 'Five'+label,one(src,boundary,outer+boundary),[expected]


def visited(text):
    return one(text,'{{ return pos','{{ behave @print(pos); return pos')


def alternatives():
    before=one(reduced,install,'    {{\n    '+install+'    nextStep(1:UInt64):void\n    }};\n')
    yield 'AfterBlock',before,[1,9,905],False
    yield 'AfterBlockTail',one(before,call,'effect '+call),[1,9,905],False
    final=one(reduced,'    '+call,'    nextStep(1:UInt64):void;\n    effect '+call)
    yield 'AfterReturn',final,[1,9,905],False
    forever=one(reduced,'    '+call,'    nextStep(1:UInt64):void;\n    '+call)
    yield 'BothCovered',forever,[1,9,909],True
    yield 'LaterOnly',one(reduced,install,'    nextStep(1:UInt64):void;\n'+install),[1,9,909],False


def trials():
    for label,text,expect,covered in alternatives():
        text=visited(text)
        yield label,text,expect,covered
        yield label+'Five',one(text,boundary,outer+boundary),expect,True


def two(tail,amount=None):
    first='    behave @print(nextStep(4:UInt64));\n'
    final='    '+('effect ' if tail else '')+call
    src=one(reduced,'    '+call,first+final)
    return one(src,boundary,outer.replace('5:UInt64',f'{amount}:UInt64')+boundary) if amount is not None else src


def independent():
    both=one(reduced,'return attempt(','return @token + attempt(')
    yield 'CallerRead',both,914
    arg=one(reduced,'-> UInt64) -> UInt64','-> UInt64, price:UInt64) -> UInt64')
    arg=one(arg,'}})','}}, @token)')
    yield 'Preparation',arg,909
    other=one(reduced,'val symbol @token:UInt64;', 'val symbol @token:UInt64;\nval symbol @fee:UInt64;')
    other=one(other,'+ @token','+ @token + @fee')
    yield 'Different',other,915
    yield 'Unseen',one(reduced,call,'return 7:UInt64'),7
    # Supplying an additional here formal keeps this comparison outside
    # the one-formal proof, even if the second offer would be unused.
    more=one(reduced,'-> UInt64) -> UInt64','-> UInt64, here extra() -> UInt64) -> UInt64')
    yield 'Another',one(more,'}})','}}, () => {{ return 7:UInt64 }})'),909
    forward=one(reduced,'proc attempt','proc through(here f(at:UInt64) -> UInt64) -> UInt64 { return f(9:UInt64) }\nproc attempt')
    relay=one(forward,call,'return through(nextStep)')
    yield 'Forward',relay,909
    yield 'ForwardAfter',one(relay,'    return through','    nextStep(4:UInt64):void;\n    return through'),909
    # Delayed uses do not qualify for the direct invocation proof.
    for i,delayed in enumerate(('    defer { nextStep(4:UInt64):void }\n','    defer nextStep(4:UInt64);\n')):
        yield 'Deferred'+str(i),one(reduced,'    '+call,delayed+'    '+call),909
    before=one(reduced,install,'    val old <- @token;\n'+install)
    yield 'BeforeRead',one(before,call,call+' + old'),914


def supporting(admit):
    methods=['proc fee(number:UInt64) -> UInt64 { return number }',
             'proc fee(flag:bool) -> UInt64 { return @token }']
    for i,order in enumerate((methods,methods[::-1])):
        text=one(reduced,'proc demo','\n'.join(order)+'\nproc demo')
        text=one(text,boundary,'    val extra <- fee(4:UInt64);\n    return extra + attempt(')
        yield f'Family{i}',text,(site(text,'demo());'),v.need)
        yield f'FamilySupplied{i}',one(text,'    val extra',outer+'    val extra'),[913]

    for label,src,want in independent():
        yield label,src,(site(src,'demo());'),v.need)
        pay=outer+('    effect @fee <- 6:UInt64;\n' if label=='Different' else '')
        if label=='Different':
            fee=one(src,boundary,'    effect @fee <- 6:UInt64;\n'+boundary)
            token=one(src,boundary,outer+boundary)
            yield 'FeeOnly',fee,[915] if admit else (site(fee,'demo());'),v.need)
            yield 'TokenOnly',token,(site(token,'demo());'),v.need)
        yield label+'Supplied',one(src,'proc demo() -> UInt64 {\n','proc demo() -> UInt64 {\n'+pay),[want]


def canonical():
    decl='val symbol @token:UInt64;'
    for home in ('One','Two'):
        (v.out/(home+'.cod')).write_text('export '+decl+'\n')
        imports='using symbol "./../../One.cod" @token;\nusing symbol "./../../'+home+'.cod" @token as @picked;'
        src=one(one(reduced,decl,imports),'+ @token','+ @picked')
        yield home,src,home=='One'
        yield home+'Supplied',one(src,boundary,outer.replace('@token','@picked')+boundary),True


def lifetime(installed):
    path=here.parents[1]/'level-2/callback-transfers/Owners.cod'
    src=path.read_text()
    if not installed:src=src.replace('where [','∀[')
    yield 'Owners',src,[41,41]
    bad=one(one(src,'    return enter','    val local <- 13:UInt64;\n    return enter'),
            'read(value)','read(local)')
    yield 'Departing',bad,('12:40','cannot prove this call can enter after cleanup')


def markers(src):
    text=one(src,quote,'behave @print(31:UInt64); return @token }')
    text=one(text,'    if (@token','    behave @print(11:UInt64);\n    if (@token')
    return text.replace('{{ return recover','{{ behave @print(pos); return recover')


def extras(src,admit):
    for tail in (False,True):
        initial=returning(src,tail)
        label='Transfer' if tail else 'Return'
        text=markers(initial)
        head=[11,20,0,11]
        entered=[9,30,31]
        yield label+'Entered',text,head+([29]+entered+[905] if tail else entered+[29,909])
        yield label+'NoEntry',cold(supply(text,None)),[7]
        yield label+'MarkedCancel',one(text,cleanup,cancel),head+([29,42] if tail else entered+[29,42])
        yield label+'Constant',constant(initial),[20,0]+([29,30,903] if tail else [30,29,903])
        yield label+'ChangedOffer',one(initial,'nextStep(at)','nextStep(at + 2:UInt64)'),receipt(tail,bonus=200)
        expired=one(initial,outer,'    {{\n'+outer+'    }};\n')
        yield label+'Expired',expired,receipt(False) if admit and not tail else absent(expired)
        # Delay token installation until after the exit is installed.
        later=one(initial,'    effect @token <- v;\n','')
        later=one(later,'    '+cleanup,'    effect @token <- v;\n    '+cleanup)
        yield label+'Late',later,receipt(tail)
        later=supply(later,None)
        yield label+'LateMissing',later,absent(later)
        # The second miss, on the very same selection, runs under eight.
        second=one(initial,'    behave @print(attempt((pos) => {{ return recover(other,pos) }},saved,9:UInt64))',
                   '''    behave @print(attempt((pos) => {{ return recover(other,pos) }},saved,9:UInt64));
    {{
        effect @token <- 8:UInt64;
        behave @print(attempt((pos) => {{ return recover(other,pos) }},saved,9:UInt64))
    }};
    behave @print(attempt((pos) => {{ return recover(other,pos) }},saved,9:UInt64))''')
        yield label+'Nested',second,absent(second)
        second=one(second,'    {{\n        effect @token','    effect @token')
        second=one(second,'\n    }};\n',';\n'+outer)
        yield label+'Repeat',second,receipt(tail)+receipt(tail,8)[2:]+receipt(tail)[2:]


def diagnostics(src):
    bad=one(src,'here nextStep(at:UInt64) -> UInt64, ','')
    bad=one(bad,' in G, v:UInt64',' in G, here nextStep(at:UInt64) -> UInt64, v:UInt64')
    return bad.replace('attempt((pos)','attempt(saved,(pos)').replace('}},saved,','}},')
