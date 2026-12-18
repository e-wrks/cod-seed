"""Three command modes per source, with the previous rejection and provider checks."""
from callers import (bp,one,use,loans,fee,local,late,head,relay,provider,nominal,inner,outer,uncovered,stop,width,pick)
import widths as wb
from verify import verify,argument,access,modes

answer='42 3 141 400 3'
changed='42 19 141 400 19'
reduced='42 3 48 307 3'
supply='this scalar symbol supply is unproved at its use'
binding='operand checking failed (code 186)'
source='source read failed (code 24)'


def no_customer(text):
    bare=text.replace('    behave @print(@fee);\n','').replace('    behave @print(@fee)\n','')
    return one(bare,outer,'')


def other_customer(text):
    return one(text,outer,outer.replace('3:', '19:'))


def other_inner(text):
    return one(text,inner,inner.replace('100:', '7:'))


def installed():
    annotated=one(local,'Large.(())(n:UInt64) -> UInt64 {','Large.(())(n:UInt64) -> UInt64 from (@fee) {')
    invoke='    behave @print(wider());\n'
    for tool in (bp.root/'build/bin/cod-booter',bp.root/'build/checked/bin/cod-booter'):
        yield tool,'Draft',fee,('23:29',source)
        yield tool,'DraftIdle',stop(uncovered),('22:29',source)
        yield tool,'Local',local,answer
        yield tool,'Cold',stop(local),'7'
        yield tool,'Outside',other_customer(local),changed
        yield tool,'Inside',other_inner(local),reduced
        yield tool,'Alone',no_customer(local),wb.outputs
        yield tool,'Open',stop(one(local,inner,'')),('12:1',supply)
        yield tool,'Mismatch',stop(one(annotated,inner,'')),('27:5',binding)
        yield tool,'Declared',stop(annotated),('28:5',binding)
        yield tool,'Late',late,'42 44 303'
        yield tool,'LateChange',other_customer(late),'42 60 319'
        yield tool,'LateIdle',stop(late),'7'
        yield tool,'Missing',one(late,outer,''),('35:1',supply)
        yield tool,'Expired',one(late,outer+invoke,invoke+outer),('36:1',supply)


def baseline():
    old=use('Prior',profile='base')
    separate=use('PriorSplit',provider('cap Ordinary;\nexport Ordinary;'),'base')
    for name,text in [('Width',width),('Counter',pick),('Fee',fee)]:
        yield old,name,text,('2:12','source read failed (code 19)')
        yield separate,name,text,('6:41','generic type instantiation')


def principal():
    tool=use('Cap')
    yield tool,'Width',width,wb.outputs
    yield tool,'Pick',pick,loans.normal
    yield tool,'Fee',fee,answer
    yield tool,'ColdFee',stop(fee),'7'
    yield tool,'Customer',other_customer(fee),changed
    yield tool,'Internal',other_inner(fee),reduced
    yield tool,'NoCustomer',no_customer(fee),wb.outputs
    yield tool,'AllBytes',wb.loop(width),wb.loop_answer
    yield tool,'Upper',wb.upper(width),wb.maximum
    yield tool,'Batch',wb.high(width),'42 141 4294967397'
    yield tool,'Reorder',wb.ordering(width,(2,1,0)),wb.outputs
    yield tool,'OtherSide',loans.swapped(pick),loans.normal
    yield tool,'LateReturn',loans.replacement(pick),'50 49 49 50 49 50'
    yield tool,'Redirect',one(pick,loans.invoke,'    pick.current = next;\n'+loans.invoke),'50 41 49 50 41 50'
    yield tool,'Abort',loans.cancel(pick),'91 41 49 49 91 41 49 49'
    for n,edit,location,reason in (
        ('Readonly',loans.readonly,'31:21',access),
        ('Owner',loans.wrong_owner,'32:21','operand checking failed (code 6)'),
    ):
        idle=edit(one(pick,loans.invoke,''))
        yield tool,n,idle,(location,reason)
        yield tool,n+'Later',idle+bp.later,(location,reason)
    for label,after,location in [('First',False,'22:18'),('Last',True,'25:18')]:
        bad=wb.reject(width,after)
        yield tool,label,bad,(location,argument)
        yield tool,label+'Later',bad+bp.later,(location,argument)


def check_fee(tool,label,src,location,declared='2:8',later=False):
    """Require the actual provider note at the cap, even after re-export."""
    path=bp.prepare(tool,label,src)
    provider_file=tool.parents[1]/'lib/cod/monad/Provider.cod'
    first=f'{path}:{location}: error: the receiver requires a symbol outside the declared cap'
    note=f'{provider_file}:{declared}: note: empty cap declared here'
    output=path.parent/'provider'
    output.mkdir()
    from subprocess import run
    for mode in modes:
        p=run([tool,mode,path,*([output] if mode==modes[1] else [])],capture_output=True,text=True,timeout=45)
        (path.parent/mode).write_text(str(p.returncode)+'\n'+p.stdout+p.stderr)
        why=path,mode,p.returncode,p.stdout,p.stderr
        assert p.returncode in (1,8) and not p.stdout and not list(output.iterdir()),why
        end=f'{path}:{len(src.splitlines())}:33: error: operand checking failed (code 10)'
        if later and mode==modes[2]:
            assert end in p.stderr,why
        else:
            assert first in p.stderr and p.stderr.find(note)>p.stderr.index(first),why
            if later: assert p.stderr.find(end)>p.stderr.index(note),why


def admissions():
    from callers import helpers,rename
    cap=use('Admissions')
    yield cap,'Called',uncovered,'25:5'
    yield cap,'Idle',stop(uncovered),'25:5'
    yield cap,'NoOuter',stop(one(uncovered,outer,'')),'24:5'
    yield cap,'Renamed',rename(stop(uncovered)),'25:5'
    yield cap,'Transitive',stop(helpers(uncovered)),'26:5'
    yield cap,'UsedTransitive',helpers(uncovered),'26:5'
    yield cap,'ReadsBefore',one(fee,inner,'    @fee:void;\n'+inner),'27:5'
    yield cap,'Preparation',one(fee,inner,'    effect @fee <- @fee;\n'),'26:5'
    yield cap,'Later',stop(uncovered)+bp.later,'25:5','2:8',True
    yield cap,'CalledLater',uncovered+bp.later,'25:5','2:8',True
    yield cap,'Other',stop(one(fee,inner,inner.replace('@fee','@other')).replace('region Shop','val symbol @other:UInt64;\nregion Shop')),'27:5'
    moved=use('Offset',provider('\n\nexport cap Ordinary;'))
    yield moved,'Moved',stop(uncovered),'25:5','4:8'


def identity():
    from callers import dual,twin,helpers,peer,rename
    absent='no selected knowhow implementation'
    invalid='generic interface recipe is outside'
    mismatch='this method does not satisfy'
    body='this generic method has no completed body'
    tool=use('Names')
    yield tool,'Operation',one(width,'Ordinary, Monad, (>>=)','Ordinary, (>>=)'),wb.outputs
    yield tool,'Head',one(width,'Ordinary, Monad, (>>=)','Ordinary, Monad'),('22:27','name binding failed (code 1)')
    yield tool,'Renamed',rename(width),wb.outputs
    yield tool,'Aliased',one(width,'Ordinary,','Ordinary, Ordinary as Alias,').replace(
        'with Ordinary in g = high','with Alias in g = high'),wb.outputs
    yield tool,'Transitive',helpers(fee),answer
    yield tool,'UncoveredStartup',one(uncovered,outer,''),('34:1',supply)
    yield tool,'LaterAlone',stop(fee)+bp.later,('30:33','operand checking failed (code 10)')
    yield tool,'CoveredReturn',fee+bp.later,('37:33','operand checking failed (code 10)')
    yield tool,'Nested',one(fee,inner,inner+'    effect @fee <- 7:UInt64;\n'),reduced
    yield tool,'NoAssertion',one(width,'with Ordinary in g = high','in g = high'),('23:20',argument)
    yield tool,'OtherParent',one(width,'data Source {','type Badge;\ndata Source <: Badge {'),wb.outputs
    yield tool,'Parent',one(width,'data Source {','data Source <: Ordinary {'),('4:16','invalid nominal parent type')
    yield tool,'Data',one(width,'data Large {}','data Large { n:Ordinary }'),('10:16','name binding failed (code 3)')
    plain=use('NoProof',provider().split('data Bound')[0])
    yield plain,'Available',stop(width),'7'
    yield plain,'Missing',width,('22:20',absent)
    yield plain,'MissingLater',one(width,wb.calls,wb.idle)+bp.later,('22:20',absent)
    split=use('Separate',provider('cap Ordinary;\nexport Ordinary;'))
    yield split,'Client',fee,answer
    double=twin()
    for key,site,reason in (('seed','22:20',absent),('shipment','24:20',absent),
                            ('high','23:20',argument),('low','22:20',argument)):
        yield double,'Present'+key,dual(stop(width),key),'7'
        yield double,'Reject'+key,dual(width,key),(site,reason)
        yield double,'Reject'+key+'Later',dual(one(width,wb.calls,wb.idle),key)+bp.later,(site,reason)
    # In this second module Ordinary has the same name and declaration
    # position as the provider. Only the defining module differs.
    def second_module(label,text):
        t=use(label)
        (t.parents[1]/'Relay.cod').write_text(text+'\n')
        return t
    same=second_module('Independent','import "monad" Monad\nexport cap Ordinary;')
    yield same,'Present',peer(stop(width),'high'),'7'
    yield same,'Reject',peer(width,'high'),('24:20',argument)
    yield same,'Counter',peer(pick,'bump'),('32:21',argument)
    private=second_module('Private','cap Ordinary;')
    yield private,'Absent',peer(width,'high'),('1:1','module selection failed (code 2)')
    other=second_module('Type','export type Ordinary;')
    yield other,'Nominal',peer(width,'high'),('22:5',argument)
    unsupported=second_module('Unsupported','val symbol @fee:UInt64;\nexport cap Ordinary with (@fee);')
    yield unsupported,'Nonempty',peer(stop(width),'high'),('2:8',invalid)
    two=provider('export cap Ordinary;\nexport cap Equal;')
    mismatched=use('WrongHead',one(two,'Monad[Ordinary]','Monad[Equal]'))
    yield mismatched,'Declaration',width,('12:18',mismatch)
    field=use('WrongField',two.replace('with Ordinary','with Equal',1))
    yield field,'Implementation',width,('22:20',body)
    nominal_only=use('RequireParents',nominal)
    yield nominal_only,'Width',width,('18:5',argument)
    yield nominal_only,'Pick',pick,('26:5',argument)
    yield nominal_only,'Fee',fee,('23:5',argument)
    no_parent=use('RequireBoundParent',provider('export type Ordinary;'))
    yield no_parent,'Unrelated',wb.client,('26:20',argument)
    sample=(bp.level/'cap-admission/Sample.cod').read_text()
    yield tool,'Local',sample,'230 1150'
    yield tool,'Lost',one(sample,'    effect @factor <- 2:UInt64\n',''),('24:5','the receiver requires a symbol')


if __name__=='__main__':
    verify('installed fee controls',installed())
    verify('previous stops',baseline())
    verify('cap callers',principal())
    verify('identity and selection',identity())
    jobs=list(admissions())
    for job in jobs:
        check_fee(*job)
    print('cap diagnostics',len(jobs),'sources',len(jobs)*3,'commands, all rejected',flush=True)
