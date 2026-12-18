"""Exercise both orders by editing the two complete callers from #77."""
from itertools import product
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'cap-handler'))
from handlers import v, one, stops, outside, no_handler, site

draft=(here/'Order.cod').read_text()
earlier=(here/'Earlier.cod').read_text()
reject='    effect @reject = () => { return 41:UInt64 };\n'
feed='    effect @token <- v;\n'
token='    effect @token <- 5:UInt64;\n'
destination='    effect @reject = () => { return 99:UInt64 };\n'
probe='    if (@token == 9:UInt64) { behave @reject() }\n'
end='\n}\ndemo();\n'
base=[11,11,51,41]


def main(text,body):
    return text[:text.index('\n',text.index('    action fed:'))+1]+body+end


def cold(text):
    return main(text,'    behave @print(7:UInt64)')


def both(text,n=5,ambient=False):
    text=one(text,'proc demo() -> void','proc demo() -> UInt64')
    # By default install both supplies after both presentations.
    offset=text.index('    action caught:') if ambient else text.index('\n',text.index('    action fed:'))+1
    text=text[:offset]+token.replace('5:UInt64',f'{n}:UInt64')+destination+text[offset:]
    return one(text,end,';\n    return run(saved)\n}\nbehave @print(demo());\n')


def nonrejecting(text):
    return one(text,probe,'')


def unhandled(text,which):
    # Change only the receiver, leaving both outer calls intact.
    if 'cap Reader' in text:
        if which=='Guard':
            return one(text,'guard(self.step)','run(self.step) + 1:UInt64')
        return one(text,'feed(self.step, self.value)','run(self.step) + 10:UInt64')
    return text.replace(reject if which=='Guard' else feed.replace('v;','self.value;'),'',1)


def uncovered(text,which):
    # The generic bodies are shared. Bypass just the outer wrapper.
    if 'cap Reader' in text:
        if which=='Guard':
            return text.replace('guard(fed)','run(fed) + 1:UInt64')
        for n in (0,9):
            text=one(text,f'feed(caught,{n}:UInt64)','run(caught) + 10:UInt64')
        return text
    outer=text.index('proc feed(')
    return text[:outer]+one(text[outer:],reject if which=='Guard' else feed,'')


def expired(text,which):
    # The last locally covered call has already returned. Its activation
    # can no longer provide the token or the synchronous destination.
    actual='fed' if which=='Guard' else 'caught'
    final=f'run({actual})' if 'cap Reader' in text else actual+'()'
    return one(text,end,';\n    behave @print('+final+')'+end)


def residual(text,which,need):
    old='@token' if which=='Guard' else '@reject'
    return text.replace('('+old+')','('+old+', '+need+')')


def trace(text):
    text=residual(residual(text,'Guard','@print'),'Feed','@print')
    guard_mark='    defer { behave @print(20:UInt64) };\n'
    feed_mark='    defer { behave @print(30:UInt64) };\n'
    text=text.replace(reject,guard_mark+reject.replace('return 41','behave @print(40:UInt64); return 41'))
    return text.replace('    effect @token <- ',feed_mark+'    effect @token <- ')


def order(text,n=0,amount=10,reverse=False):
    text=one(text,'value <- 0:UInt64',f'value <- {n}:UInt64')
    text=one(text,'feed(caught,0:UInt64)',f'feed(caught,{n}:UInt64)')
    if reverse:
        for value in (n,9):
            a=f'    behave @print(feed(caught,{value}:UInt64))'
            b='    behave @print(guard(fed))'
            text=one(text,a+';\n'+b,b+';\n'+a)
    return text.replace(' + 10:UInt64',f' + {amount}:UInt64')


def expected(n=0,amount=10,reverse=False,marked=False):
    log=[]
    for value in (n,9):
        for outer in (('Guard','Feed') if reverse else ('Feed','Guard')):
            if marked:
                if value==9:log.append(40)
                log.extend([20,30] if outer=='Feed' else [30,20])
            if value==9:
                log.append(41+amount if outer=='Feed' else 41)
            else:
                log.append(value+1+amount)
    return log


def schedules(src):
    for n,amount,reverse,marked in product((0,3),(10,0),(False,True),(False,True)):
        name=f'Pair{n}Add{amount}R{int(reverse)}M{int(marked)}'
        text=order(src,n,amount,reverse)
        yield name,trace(text) if marked else text,expected(n,amount,reverse,marked)
    yield 'Cold',cold(src),[7]
    yield 'ColdTrace',cold(trace(src)),[7]
    yield 'Always',nonrejecting(src),[11,11,20,20]
    for n in (5,9):
        tail=[5 if n==5 else 99]
        yield f'After{n}',both(src,n),base+tail
        yield f'AfterTrace{n}',both(trace(src),n),expected(marked=True)+tail
        yield f'AfterZero{n}',both(nonrejecting(src),n),[11,11,20,20,n]
    yield 'Early',both(src,ambient=True),base+[5]
    yield 'FallThrough',both(uncovered(src,'Guard')),[11,11,51,99]
    yield 'AmbientToken',both(uncovered(src,'Feed')),[16,11,16,41,5]


def at_use(text,which='Fee'):
    return site(text,'demo();'),no_handler if which=='Guard' else v.need


def at_binding(text,which):
    if 'cap Reader' in text:
        name='caught' if which=='Guard' else 'fed'
        return site(text,'action '+name+':'),outside
    return site(text,'proc (const '+which+' in G)'),v.need


def idle_with_both(text):
    return one(both(cold(text),ambient=True),'    return run(saved)','    return 7:UInt64')


def obligations(src):
    for which in ('Feed','Guard'):
        for free,text in enumerate((src,nonrejecting(src))):
            stem=which+str(free)
            inside=unhandled(text,which)
            for suffix,edit in (('Live',inside),('Unused',cold(inside)),
                                ('Ambient',idle_with_both(inside)),('Both',both(inside))):
                yield stem+suffix,edit,at_binding(edit,which)
            outside_call=uncovered(text,which)
            yield stem+'Cold',cold(outside_call),[7]
            yield stem+'Uncovered',outside_call,at_use(outside_call,which)
            stale=expired(text,which)
            yield stem+'Expired',stale,at_use(stale,which)
            # The previous calls have already returned with both supplies
            # present. Leave just one at the final use of saved.
            missing=one(both(text),destination if which=='Guard' else token,'')
            want=no_handler if which=='Guard' else v.need
            yield stem+'Saved',missing,(site(missing,'demo());'),want)
    constant=one(nonrejecting(src),'    return @token','    return 0:UInt64')
    yield 'Constant',constant,[11]*4
    for which in ('Feed','Guard'):
        lost=idle_with_both(unhandled(constant,which))
        yield which+'Constant',lost,at_binding(lost,which)
        lost=uncovered(constant,which)
        yield which+'ConstantUse',lost,at_use(lost,which)


def with_fee(text,which,published):
    # Feed's ten or guard's one now comes from a third symbol. The
    # original Reader declaration and the Probe body stay untouched.
    text=one(text,'region Grammar','val symbol @fee:UInt64;\nregion Grammar')
    if published:
        text=residual(text,which,'@fee')
    increment='10' if which=='Feed' else '1'
    return text.replace(' + '+increment+':UInt64',' + @fee')


def fees(src):
    for which,amount in (('Feed',10),('Guard',1)):
        whole=with_fee(src,which,True)
        pay=f'    effect @fee <- {amount}:UInt64;\n'
        def installed(text):
            return one(text,'    action caught:',pay+'    action caught:')
        yield which+'Fee',installed(whole),base
        yield which+'FeeMissing',whole,at_use(whole)
        yield which+'FeeIdle',cold(whole),[7]
        missing=installed(idle_with_both(with_fee(src,which,False)))
        yield which+'FeeUnpublished',missing,at_binding(missing,which)
        expr='feed(caught,0:UInt64)' if which=='Feed' else 'guard(fed)'
        single=main(whole,'    behave @print('+expr+')')
        yield which+'Alone',single,at_use(single)
        yield which+'Paid',installed(single),[11]
        # The other order enters the same helper under a receiver.
        alternate='guard(fed)' if which=='Feed' else 'feed(caught,0:UInt64)'
        inside=main(whole,'    behave @print('+alternate+')')
        yield which+'Transitive',inside,at_use(inside)
        yield which+'TransitivePaid',installed(inside),[11]
        # Remove the immediate read but keep the wider public promise.
        # Calling the helper on the other wrapper no longer owes fee.
        wider=one(src,'region Grammar','val symbol @fee:UInt64;\nregion Grammar')
        wider=residual(wider,which,'@fee')
        yield which+'WideDirect',main(wider,'    behave @print('+expr+')'),[11]
        public=main(wider,'    behave @print('+alternate+')')
        yield which+'WideStep',public,at_use(public)
        yield which+'WideStepPaid',installed(public),[11]
        stale=one(whole,'    action caught:','    {{\n'+pay+'    }};\n    action caught:')
        yield which+'LostFee',stale,at_use(stale)
        changed=one(installed(whole),pay,'    effect @fee <- 4:UInt64;\n')
        yield which+'Change',changed,[5,5,45,41] if which=='Feed' else [14,14,51,41]


def extracted():
    # Keep the installed lists but call two concrete Reader helpers
    # from the receivers, as in the historical comparison.
    inner=earlier[earlier.index('proc feed('):earlier.index('proc demo(')]
    inner=(inner.replace('proc feed(','proc feedReader(').replace('proc guard(','proc guardReader(')
           .replace('from (@token)','from (@token, @reject)').replace('from (@reject)','from (@token, @reject)')
           .replace('return p()','return run(p)'))
    src=one(earlier,reject+'    return run(self.step) + 1:UInt64','    return guardReader(self.step)')
    src=one(src,'    effect @token <- self.value;\n    return run(self.step) + 10:UInt64',
            '    return feedReader(self.step, self.value)')
    return one(src,'data Guard',inner+'data Guard')


def concrete():
    # Retain both call chains, with one procedure per distinct input cap.
    def specialize(body,cap):
        return body.replace('with M in G','with '+cap+' in G').replace('cap M, ','')
    run=draft[draft.index('proc run('):draft.index('proc feed(')]
    feed_body=draft[draft.index('proc feed('):draft.index('proc guard(')]
    guard_body=draft[draft.index('proc guard('):draft.index('data Guard')]
    methods=(specialize(run,'Reader')+
             specialize(run,'NeedsToken').replace('proc run(','proc runCaught(')+
             specialize(run,'CanReject').replace('proc run(','proc runFed(')+
             specialize(feed_body,'Reader').replace('proc feed(','proc feedReader(')+
             specialize(guard_body,'Reader').replace('proc guard(','proc guardReader(')+
             specialize(feed_body,'NeedsToken').replace('run(p)','runCaught(p)')+
             specialize(guard_body,'CanReject').replace('run(p)','runFed(p)'))
    clients=draft[draft.index('data Guard'):].replace('guard(self.step)','guardReader(self.step)').replace(
        'feed(self.step,','feedReader(self.step,')
    return draft[:draft.index('proc run(')]+methods+clients


def explicit(src):
    src=src.replace('run(p)','run(p) where [M,G]')
    src=src.replace('guard(self.step)','guard(self.step) where [Reader,G]')
    src=src.replace('feed(self.step, self.value)','feed(self.step, self.value) where [G -> G, Reader -> M]')
    src=src.replace('guard(fed)','guard(fed) where [CanReject,g]')
    for n in (0,9):
        text=f'feed(caught,{n}:UInt64)'
        src=one(src,text,text+' where [NeedsToken,g]')
    return src


def isolated(src,which,internal):
    # Remove just one installation from a helper. Keep both calls of
    # that helper wherever the other side still needs it.
    name=which.lower()
    begin=src.index('proc '+name+'(')
    end=src.index('\n}',begin)+2
    block=src[begin:end]
    missing=one(block,feed if which=='Feed' else reject,'')
    if internal:
        altered=src.replace(name+'(self.step',name+'Uncovered(self.step')
    else:
        operand='caught' if which=='Feed' else 'fed'
        altered=src.replace(name+'('+operand,name+'Uncovered('+operand)
    return altered[:end]+'\n'+missing.replace('proc '+name+'(','proc '+name+'Uncovered(')+altered[end:]


def private():
    yield 'Explicit',explicit(draft),base
    yield 'Renamed',draft.replace('with M in G','with C in G').replace('cap M','cap C'),base
    for which in ('Guard','Feed'):
        for n,src in enumerate((draft,nonrejecting(draft))):
            inner=idle_with_both(isolated(src,which,True))
            yield which+str(n)+'LocalMissing',inner,at_binding(inner,which)
            outer=isolated(src,which,False)
            yield which+str(n)+'CallerMissing',outer,at_use(outer,which)
            yield which+str(n)+'CallerUnused',cold(outer),[7]
            if n==0:
                yield which+'Ambient',both(outer),[11,11,51,99] if which=='Guard' else [16,11,16,41,5]
