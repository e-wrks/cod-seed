"""Compare installed inputs, the prior cumulative driver and private libraries."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from subprocess import run
import os
from clients import (root,work,prepare,stage,spec,provider,migrate,controls,
    load,one,twice,score,adapt,mixed,direct,scalar,chain,calls,cold,fail,move,
    retained,twocalls,retire,escape,readonly,writes,later,altered,naked,local,concrete,encoded,linked,survive,
    distinct,old,number,identity,equal,suffix,together,numeric_only)

assert __debug__
modes=('--check-declarations','--emit-c-provider','--run')
reading='source read failed (code 7)'
missing='module selection failed (code 2)'
argument='operand checking failed (code 2)'
access='operand checking failed (code 7)'
generic='generic call instantiation'
type_limit='generic type instantiation'
body='this method does not satisfy'


def check(job):
    tool,label,src,expected=job
    path=prepare(tool,label,src)
    dest=path.parent/'provider'
    dest.mkdir()
    counts=Counter()
    for mode in modes:
        outcome=expected.get(mode,'') if isinstance(expected,dict) else expected
        p=run([tool,mode,path,*([dest] if mode==modes[1] else [])],text=True,
              capture_output=True,timeout=45)
        (path.parent/mode).write_text(str(p.returncode)+'\n'+p.stdout+p.stderr)
        why=path,mode,outcome,p.returncode,p.stdout,p.stderr[:800]
        if outcome is None:
            # An isolated, pre-existing hosting failure, never counted as a pass.
            assert mode==modes[2] and label=='LoanAcrossGrowth',why
            assert p.returncode==139 and not p.stdout,why
            counts['known host faults']+=1
        elif isinstance(outcome,tuple):
            at,reason=outcome
            assert p.returncode in (1,2,8) and not p.stdout and f':{at}: error: {reason}' in p.stderr,why
            if mode==modes[1]: assert not list(dest.iterdir()),why
            if label.endswith('Later') and mode!=modes[2]:
                last=f':{len(src.splitlines())}:33: error:'
                assert p.stderr.find(last)>p.stderr.index(reason) and p.returncode==8 and "operand checking failed (code 10)" in p.stderr,why
            counts['rejections']+=1
        else:
            assert not p.returncode and not p.stderr,why
            if mode==modes[1]:
                assert all((dest/('cod_providers.'+ext)).is_file() for ext in ('c','h')),why
            if mode==modes[2]:
                assert p.stdout.split()==outcome.split(),why
            counts['accepted']+=1
    return counts


def ordinary():
    for installed,tool in ((True,root/'build/bin/cod-booter'),(True,root/'build/checked/bin/cod-booter'),
                           (False,work/'base/build/bin/cod-booter'),(False,work/'trial/build/bin/cod-booter')):
        for name,text,expect in controls():
            yield tool,name,text if installed else migrate(text),expect
        yield tool,'DraftTwice',twice,('11:37' if installed else '27:5',reading)
        yield tool,'DraftConcrete',score,('11:37',reading) if installed else ('1:17',missing)


def verify(name,jobs):
    jobs=list(jobs)
    with ThreadPoolExecutor(int(os.getenv('JOBS','3'))) as pool:
        totals=sum(pool.map(check,jobs),Counter())
    assert sum(totals.values())==3*len(jobs)
    print(name,len(jobs),'sources',3*len(jobs),'commands',dict(totals),flush=True)


def libraries():
    """Hold each signature fixed for a complete compilation."""
    single=numeric_only()
    pair=direct('(x >>= k) >>= h')
    for origin in ('base','trial'):
        standalone=work/origin/'build/bin/cod-booter'
        src=load('Projection')
        alone={key:('12:21','operand checking failed (code 5)') for key in modes[:2]}
        yield standalone,'LoanAcrossGrowth',src,{**alone,modes[2]:None}
        yield standalone,'NoGrowth',src.replace('    const ref block = make Growth(1048576:UInt64,7:UInt8) in g;',''),{**alone,modes[2]:'9'}
        yield standalone,'NoRelay',src.replace('lend(a.root)','a.root'),'9'
        yield standalone,'Regional',src.replace('past:UInt64','ptr next:Tree, past:UInt64').replace(
            '{ past <-','{ next = null; past <-'),'9'
        value=stage(origin+'Value',origin,provider(''))
        borrow=stage(origin+'Borrow',origin,provider('view const '))
        for tool,scalar_result,first_result in ((value,'20 20',('36:21',argument)),
                                                (borrow,('41:21',generic),'115 75')):
            yield tool,'First',naked,first_result
            yield tool,'Numeric',single,scalar_result
            yield tool,'Inline',pair,('36:22',argument) if tool==value else ('36:21',generic)
            yield tool,'Concrete',concrete,('43:21',argument if tool==value else generic)
            yield tool,'Relay',mixed(),('37:21',argument if tool==value else generic)
            yield tool,'Split',old,('36:21',argument) if tool==value else ('37:21',generic)
    prior=stage('prior','base',spec)
    for label,text in [('Local',local),('Concrete',concrete),('Relay',mixed())]:
        yield prior,label,text,('11:18',body)
    head,implementation,helper=spec
    for label,files,outcome in (
        ('Requirement',(provider('view const ')[0],implementation,helper),('11:18',body)),
        ('Implementation',(head,implementation.replace('k:[val const','k:[view const'),helper),('11:18',body)),
        ('Storage',(head,implementation.replace('next:[val const','next:[view const'),helper),
         ('37:21','this generic method has no completed body')),
        ('RelaySecond',(head,implementation,helper.replace('val const B','view const B')),('37:21',generic)),
        ('RelayFirst',(head,implementation,helper.replace('val const A','A')),('37:21',argument)),
        ('Named',(head,implementation.replace('return self.next(self.first())',
                    'view a:A := self.first(); return self.next(a)'),helper),
         ('8:12','this binding requires a lexical record type'))):
        yield stage(label,'trial',files),label,cold,outcome


def programs():
    tool=stage('Pass','trial',spec)
    yield tool,'ViewKind',encoded,('31:21','source read failed (code 24)')
    yield tool,'FixedCap',adapt(score),('30:16',type_limit)
    yield tool,'One',naked,'115 75'
    yield tool,'Separate',old,'1150 750'
    yield tool,'Paired',direct('(x >>= k) >>= h'),'1150 750'
    yield tool,'Scalar',numeric_only(),'20 20'
    yield tool,'Together',together(),'1150 750 1150 750'
    yield tool,'TogetherReverse',together(False),'1150 750 1150 750'
    for reverse in (False,True):
        yield tool,'Plain'+str(reverse),distinct(reverse,False),'200 21 200'
        yield tool,'Explicit'+str(reverse),distinct(reverse),'200 21 200'
        plan=(number+chain+calls if reverse else chain+calls+number)
        yield tool,'Both'+str(reverse),scalar(mixed(),plan),'200 1150 750' if reverse else '1150 750 200'
    for logical,source in [('Local',local),('Typed',concrete),('Imported',mixed())]:
        yield tool,logical,source,'1150 750'
        yield tool,logical+'Silent',one(source,calls,'    behave @print(reader.saved)\n'),'1'
        yield tool,logical+'Abort',fail(source),'91 41'
        yield tool,logical+'Written',one(source,'action report =','action report:[-> UInt64] with Ordinary in g ='),'1150 750'
        yield tool,logical+'Changed',one(source,'self.chosen -> root','self.following -> root'),'120 750'
        yield tool,logical+'Held',one(source,calls,'''    view selected := x();
    behave @print(report());
    spare.past <- 9:UInt64;
    behave @print(h(k(selected)))
'''),'750 1190'
        different=altered(source,'other').replace('-> Hit[','-> Other[')
        yield tool,logical+'Another',different,('44:21',argument) if logical=='Typed' else '1150 750'
        for variant in ('scalar','mutable','other','split'):
            change=altered(one(source,calls,suffix),variant)
            site=next(n for n,line in enumerate(change.splitlines(),1) if 'action report =' in line)
            alone=one(change,change.splitlines(True)[site-1],'')
            yield tool,logical+variant+'Alone',alone,'1'
            issue='operand checking failed (code 6)' if variant=='split' else argument
            yield tool,logical+variant,change,(f'{site}:21',issue)
            yield tool,logical+variant+'Later',change+later,(f'{site}:21',issue)
    yield tool,'Identity',identity,'150 1750'
    yield tool,'Equal',equal,'1150 750'
    yield tool,'SamePast',equal.replace('past <- 2:UInt64','past <- 5:UInt64'),'1150 750'
    yield tool,'Live',one(mixed(),calls,'    reader.chosen = original;\n'+calls),'150 750'
    yield tool,'Two',retained,'750 1190'
    yield tool,'Borrowed',linked,'9'
    yield tool,'RelayLoan',survive,{mode:('29:12','operand checking failed (code 5)') if mode!=modes[2] else '9' for mode in modes}
    yield tool,'ProjectionStop',retire,('28:12','operand checking failed (code 10)')
    nullable=cold.replace('        self.chosen.past <- 5:UInt64;','').replace('ref chosen:','ptr chosen:')
    yield tool,'Unproved',nullable,('19:35',argument)
    yield tool,'Absent',nullable.replace('chosen = spare','chosen = null'),('19:35',argument)
    yield tool,'Null',cold.replace('self.chosen -> root','null -> root'),('19:35',argument)
    yield tool,'Access',readonly,('33:5',access)
    yield tool,'NoRead',cold.replace('view const Hit[g]','view Hit[g]'),('34:5',argument)
    yield tool,'NoBits',cold.replace('view const Hit[g]','val const Hit[g]'),('34:25','lexical record is outside')
    yield tool,'Extra',cold.replace('val saved:UInt64,','val saved:UInt64, val more:UInt64,').replace(
        'self.saved -> saved','self.saved -> saved, 7:UInt64 -> more'),('37:21',generic)
    yield tool,'Loan',load('Loan'),('6:6','operand checking failed (code 4)')
    yield tool,'Receiver',load('Loan').split('data Increment')[0],('6:6','operand checking failed (code 4)')
    value=load('Loan').replace('proc (Counter in G).(())() -> ref UInt64 in G ∀[const owner G]',
                               'const proc Counter.(())() -> UInt64').replace('-> ref UInt64 in g','-> UInt64')
    yield tool,'LoanInput',value,('19:5','operand checking failed (code 186)')
    for label,text,issue in [('Slot',escape,('28:5','operand checking failed (code 5)')),('Writes',writes,('22:5',access))]:
        yield tool,label,text,issue
        yield tool,label+'Later',text+later,issue
    effect=mixed().replace('region Arena','val symbol @price:UInt64;\nregion Arena').replace('return tag','return @price + tag')
    yield tool,'Uncovered',effect,('42:1','this scalar symbol supply is unproved')
    yield tool,'Late',one(effect,calls,'    effect @price <- 1:UInt64;\n'+calls),'1160 760'
    for width in (32,64):
        yield tool,'Moved'+str(width),move(mixed(),width,calls),'1150 750'
        yield tool,'Receipts'+str(width),move(retained,width,twocalls),'750 1190'
        yield tool,'Surviving'+str(width),move(linked,width,'    spare.past'),'9'


if __name__=='__main__':
    verify('ordinary',ordinary())
    verify('profiles',libraries())
    verify('clients',programs())
