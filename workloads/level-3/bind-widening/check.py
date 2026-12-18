"""Run each complete program in checking, provider and hosted modes."""
from itertools import permutations
from widths import (bp,one,bind,legacy,promote,trace,client,direct,exact,wider,batch,bad,
                    plans,calls,idle,issue,altered,too_big,outputs,maximum,visits,upper,
                    high,only,reject,ordering,retype,same,loop,loop_answer,advance,
                    advance_answer,repeat,facade,explicit,as_val,numeric_result,applied,earlier,converted,
                    first_bind,second_bind,two_prints)
import verify as previous

bad_type=previous.argument


def installed():
    for tool in (bp.root/'build/bin/cod-booter',bp.root/'build/checked/bin/cod-booter'):
        yield tool,'Ordinary',issue,'42 42'
        yield tool,'BothUpper',upper(issue),'256 256'
        yield tool,'Different',altered,'42 141'
        yield tool,'DifferentUpper',upper(altered),'256 355'
        yield tool,'Narrow',too_big,('18:19',bad_type)
        yield tool,'Unused',too_big.replace('    behave @print(f(a));','    if (false) { behave @print(f(a)) };'),('18:32',bad_type)
        yield tool,'Initial',earlier,('19:19',bad_type)
        yield tool,'Flip',one(earlier,first_bind+'\n'+second_bind,second_bind+'\n'+first_bind),('18:19',bad_type)
        yield tool,'InitialCold',one(earlier,two_prints,idle),('19:19',bad_type)
        lone=one(one(earlier,first_bind+'\n',''),'    behave @print(narrow());\n','')
        yield tool,'JustLarge',lone,('18:19',bad_type)
        yield tool,'RetypedSource',lone.replace('Source { n:UInt8','Source { n:UInt64').replace(
            '-> UInt8','-> UInt64').replace('41:UInt8','41:UInt64'),'42'
        yield tool,'JustSmall',one(one(earlier,second_bind+'\n',''),';\n    behave @print(wide())',''),'42'
        yield tool,'RetypedLarge',converted,'42 42'
        yield tool,'Direct',direct,outputs
        yield tool,'Upper',upper(direct),maximum
        yield tool,'NarrowBatch',direct.replace('300:UInt64','41:UInt64').replace('large(full())','small(full())'),('24:19',bad_type)
        yield tool,'Retype',retype(direct),('20:5',bad_type)
        yield tool,'Draft',bind,('18:29','source read failed (code 24)')
        yield tool,'Legacy',legacy,('23:20',bad_type)
        yield tool,'Cold',one(legacy,calls,idle),('23:20',bad_type)
        yield tool,'FirstWide',ordering(legacy,(1,0,2)),('22:20',bad_type)
        yield tool,'OnlyWide',only(legacy,wider),('22:20',bad_type)
        identities=legacy.replace(wider+'\n','').replace('    behave @print(wider());\n','')
        yield tool,'Exact',identities,'42 400'
        yield tool,'AfterExact',identities.replace('300:UInt64','41:UInt64').replace(batch,batch+'\n'+bad),('24:18',bad_type)
        yield tool,'Extra',promote,outputs
        yield tool,'Limit',upper(promote),maximum
        yield tool,'Large',high(promote),'42 141 4294967397'
        yield tool,'Largest',promote.replace('300:UInt64','18446744073709551515:UInt64'),'42 141 18446744073709551615'
        yield tool,'Again',advance(promote),advance_answer
        yield tool,'AllBytes',loop(promote),loop_answer
        yield tool,'Reversed',promote.replace(exact+'\n','').replace(batch,batch+'\n'+exact),outputs
        yield tool,'Trace',trace,visits
        yield tool,'Assembled',trace.split('    behave @print(exact());')[0]+'}\ndemo();\n','1'
        for name,site,line,extra in [('Before','24:18',exact,bad+'\n'+exact),('After','28:18',batch,batch+'\n'+bad)]:
            negative=one(one(promote,'300:UInt64','41:UInt64'),line,extra)
            yield tool,name,negative,(site,bad_type)


def original():
    for profile in ('trial','final'):
        old=facade('Value'+profile,profile,bp.provider(''))
        yield old,'Wide',client,('27:20',bad_type)
        yield old,'OnlySmall',only(client,exact),'42'
        yield old,'OnlyWide',only(client,wider),('26:20',bad_type)
        yield old,'OnlyBig',only(client,batch),'400'
    prior=facade('Before','trial')
    yield prior,'WidthBind',bind,('18:5',bad_type)
    yield prior,'Plans',client,('26:20',bad_type)
    yield prior,'Small',only(client,exact),('26:20',bad_type)
    yield prior,'Large',only(client,wider),('26:20',bad_type)
    yield prior,'Batch',only(client,batch),'400'
    yield prior,'Retype',retype(client),('25:5',bad_type)
    yield prior,'NoBind',one(one(client,plans,''),calls,idle),'7'
    yield prior,'Direct',direct,outputs


def agreement():
    # Drop the obligation on either side of the provider boundary, or use
    # the result binder for the stored input even when both types are UInt64.
    head,provider,relay=bp.spec
    body=('26:20','this generic method has no completed body')
    signature=('11:18','this method does not satisfy')
    for name,files,expected in (
        ('Requirement',(bp.head,provider,relay),signature),
        ('Method',(head,one(provider,'k:[val const','k:['),relay),signature),
        ('Field',(head,one(provider,'next:[val const','next:['),relay),body),
        ('OtherBinder',(head,one(provider,'next:[val const A','next:[val const B'),relay),body)):
        tool=facade(name,'final',files)
        for label,line in [('Wide',wider),('Full',batch)]:
            yield tool,label,one(one(client,plans,line),calls,idle),expected


def bound():
    tool=facade('After','final')
    yield tool,'WidthBind',bind,('18:5',bad_type)
    yield tool,'Plans',client,outputs
    yield tool,'NoChild',one(client,calls,idle),'7'
    yield tool,'Limit',upper(client),maximum
    yield tool,'High',high(client),'42 141 4294967397'
    yield tool,'Largest',client.replace('300:UInt64','18446744073709551515:UInt64'),'42 141 18446744073709551615'
    yield tool,'UpperBit',client.replace('300:UInt64','9223372036854775809:UInt64'),'42 141 9223372036854775909'
    yield tool,'Match',same(client),'42 42 301'
    yield tool,'Exact',only(client,exact),'42'
    yield tool,'Wide',only(client,wider),'141'
    yield tool,'Batch',only(client,batch),'400'
    yield tool,'Delay',repeat(client),'1 42 355 4294967397 101'
    yield tool,'UseAgain',advance(client),advance_answer
    yield tool,'Typed',one(client,'action wider =','action wider:[-> UInt64] with Ordinary in g ='),outputs
    yield tool,'ColdWide',one(one(client,plans,wider),calls,idle),'7'
    yield tool,'WrongSource',one(client,'single:[-> UInt8]','single:[-> UInt64]'),('23:5',bad_type)
    yield tool,'ColdNarrow',one(one(client,plans,bad),calls,idle).replace('300:UInt64','41:UInt64'),('26:18',bad_type)
    yield tool,'Unvisited',one(one(client,plans,plans+'\n    if (false) { action wrong = full >>= small }'),
                               calls,idle),('29:33',bad_type)
    yield tool,'Extra',explicit(client),outputs
    yield tool,'Twice',applied(client),'241'
    yield tool,'Unsupported',numeric_result(client,'UInt32'),('26:20',bad_type)
    yield tool,'Retype',retype(client),('25:5',bad_type)
    yield tool,'NoRead',retype(one(one(client,plans,''),calls,idle)),('25:5',bad_type)
    for order in permutations(range(3)):
        label=''.join(map(str,order))
        src=ordering(client,order)
        yield tool,'Use'+label,advance(src),advance_answer
        yield tool,'All'+label,loop(src),loop_answer
        yield tool,'Explicit'+label,as_val(src),outputs
        for part,site in (('First','26:18'),('Last','29:18')):
            invalid=reject(client,part=='Last').replace(plans,'\n'.join(plans.splitlines()[i] for i in order))
            yield tool,part+label,invalid,(site,bad_type)
            yield tool,part+label+'Later',invalid+bp.later,(site,bad_type)


if __name__=='__main__':
    previous.verify('installed',installed())
    previous.verify('baseline and fixed signatures',original())
    previous.verify('implementation agreement',agreement())
    previous.verify('widths',bound())
