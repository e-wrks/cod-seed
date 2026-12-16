"""Native expressions. The compiler reads every operation, binding and provider."""
from pathlib import Path
import shutil
import subprocess as sp
import sys
from tempfile import TemporaryDirectory
here = Path(__file__).resolve().parent
prior = here.parent/'native-action-bind'
contract = here.parent/'action-contracts/native'
tool = Path(sys.argv[1]).resolve()
wanted = set(sys.argv[2:])
seen, failed = set(), []
wrong = 'code 2)'
limit = 'outside the supported compiler profile'
missing = 'no selected knowhow implementation'
supply = 'symbol supply is unproved'


def case(label, source, value='41', error='', move=False):
    if wanted and label not in wanted:
        return
    seen.add(label)
    name = label+'.cod'
    (w/name).write_text(source)
    for mode in ['--check-declarations','--emit-c-provider','--run']:
        p = sp.run([compiler,mode,name]+(['.'] if mode=='--emit-c-provider' else []),
                   cwd=w,text=True,capture_output=True)
        if error:
            ok = p.returncode in (1,2,6,8) and error in p.stderr
        else:
            ok = p.returncode==0 and p.stdout.split()==(value.split() if mode=='--run' else [])
        if not ok:
            print('unexpected',label,mode,p.returncode,p.stdout[:160],p.stderr[:280],flush=True)
            failed.append(label)
            return
    if move:
        sp.run([compiler,name,'client.o'],cwd=w,check=True)
        sp.run([compiler.with_name('clang'),'client.o','-Wl,--wrap=mremap',
                here.parent/'fixity-expressions/observe_move.c',w/'lib/libcod-runtime.a','-o','observe'],
               cwd=w,check=True)
        p = sp.run([w/'observe'],cwd=w,text=True,capture_output=True,check=True)
        assert p.stdout.split()==('result region moved 17 90 41 31 41 '*2).split(), p.stdout
    print(label,error or value,flush=True)


def old(name):
    return (prior/'native'/(name+'.cod')).read_text()


def read(name):
    return (here/'native'/(name+'.cod')).read_text()


def cases():
    ordinary = read('Ordinary')
    (w/'Ordinary.cod').write_text(ordinary)
    (w/'Policy.cod').write_text(ordinary.replace('Ordinary','Parsing'))
    (w/'Invoke.cod').write_text(old('Identity').replace('action[-> A] with M throwing X in G','A').replace('return x','return x()'))
    run = old('Run')
    case('Run',run)
    case('Inverse',run.replace('false };','true };').replace('if (result())','if (!result())'))
    case('Alias',run.replace('Twice.cod" twice','Twice.cod" twice as apply_pair').replace('= twice','= apply_pair'))
    case("Receiving",run.replace('using "./Ordinary','import "./Ordinary'))
    case("ReceivingHelper",run.replace('using "./Twice','import "./Twice'),error="import interpretation")
    case('Missing',run.replace('{ Ordinary, Monad }','Ordinary'),error=missing)
    case('WrongInput', run.replace('to_bit);','x);'),error=wrong)
    case('OtherOwner',run.replace('    action to_bit','    own region other:Grammar <- make region {};\n    action to_bit').replace(
        'in g = make Bit in g','in other = make Bit in other'),error='code 6)')
    direct = run.replace('using "./Twice.cod" twice','using "monad" (>>=)').replace('twice(x,to_number,to_bit)','x >>= to_number >>= to_bit')
    case('Direct',direct)
    case('DirectMissing',direct.replace('{ Ordinary, Monad }','Ordinary'),error=missing)
    case('Carrier',old('Carrier'),'10 20 30 41')
    for i,(base,answer) in enumerate([(read('TraceUse'),'99 10 20 30 41'),(read('Checked'),'99 10 20 41')]):
        for name in ['Ordinary','Parsing']:
            case(name+'Test'+str(i),base.replace('Ordinary.cod',('Policy' if name=='Parsing' else 'Ordinary')+'.cod').replace('Ordinary',name),answer)
    use = 'using "./Identity.cod" keep\n'
    keep = use+run[run.index('using symbol'):].replace('twice(x,to_number,to_bit)','keep(x)')
    keep = 'using "./PolicyTypes.cod" { Parsing, Predicate }\n'+keep.replace('Ordinary','Parsing')
    case('NoHead',keep)
    case('InvokeUse',keep.replace('Identity.cod','Invoke.cod').replace('action result = keep(x)','val result <- keep(x)').replace('result()', 'result'))
    case('Nested',keep.replace('keep(x)','keep(keep(x))'))
    case('Clause',keep.replace('keep(x)','keep(x) where [Parsing -> M]'),error=limit)
    case('One',run.replace('Twice.cod" twice','OneBind.cod" link').replace(
        'twice(x,to_number,to_bit)','link(x,to_number)').replace('if (result())','if (result() != 0:UInt64)'))
    call = 'twice(x,to_number,to_bit)'
    case('Hidden',use+run.replace(call,'keep('+call+')'))
    case('Continue',use+run.replace(call,'twice(keep(x),to_number,to_bit)'))
    case('Again',use+run.replace(call,call+'; action next = twice(keep(result),to_number,to_bit)').replace('if (result())','if (next())'))
    case('Local',keep.replace('using "./PolicyTypes.cod" { Parsing, Predicate }','type Parsing;').replace('action result =','action result:[-> bool] with Parsing in g ='))
    saved = read('Departure')
    case('Saved',saved,'17 90 41 31 41 17 90 41 31 41',move=True)
    case('MissingSupply',saved.replace('effect @trace <- 24:UInt64;',''),error=supply)
    case('MissingCatch',saved.replace('try { before():void } catch (f:const Fault) { behave @print(f.mark) }','before():void'),error='exception')
    for name in ['Counted','Empty']:
        for local in [True, False]:
            prefix = '' if local else 'using "./Counted.cod" '+name+'\n'
            count = old('Count').split('\n',1)[1]
            if local:
                count = count.replace('data P {','export type '+name+';\n'+('export const proc Counted.size() -> UInt64;\n' if name=='Counted' else '')+'data P {')
            for i in range(2):
                a,b = 'data P <: Parsing;', 'data P <: '+name+';'
                entry = count.replace('data P <: Parsing;\ndata P <: Counted;',(a+'\n'+b if not i else b+'\n'+a))
                case(name+str(int(local))+str(i),prefix+entry)
    brand = read('Prices')
    for i in range(2):
        a,b = ('price','weight') if i==0 else ('weight','price')
        client = brand.replace('FIRST',a).replace('SECOND',b)
        case('Prices'+str(i),client)
        case('WrongBrand'+str(i),client.replace('keep(price);\n    return','keep(weight);\n    return'),error=wrong)
        case('WrongFamily'+str(i),client.replace('keep(price);\n    return','keep(other);\n    return'),error=wrong)

    (w/'Original.cod').write_text(old('Ordinary'))
    case('Spelled',run.replace('Ordinary.cod','Original.cod'))
    case('DirectGrouped',direct.replace('x >>= to_number','(x >>= to_number)'))
    case('DirectNamed',direct.replace('action result = x >>= to_number >>= to_bit;', 'action p = x >>= to_number; action result = p >>= to_bit;'))
    case('DirectImport',direct.replace('using "./Ordinary','import "./Ordinary'))
    case('SameName',keep.replace('using "./PolicyTypes.cod" { Parsing, Predicate }','using "./PolicyTypes.cod" Parsing as Required\ntype Parsing;').replace('action result =','action result:[-> bool] with Required in g ='),error=wrong)
    (w/'Facade.cod').write_text('export import "./PolicyTypes.cod" Parsing as Read\n')
    (w/'Surface.cod').write_text('export import "./Facade.cod" Read as PublicRead\n')
    case('Forward',keep.replace('using "./PolicyTypes.cod" { Parsing, Predicate }','using "./Surface.cod" PublicRead as Parsing'))
    case('CountInferred',run.replace('data Initial <: Ordinary;','type Spare; data Initial <: Spare; data Initial <: Ordinary;').replace(' with Ordinary in g',' in g'))
    (w/'Decide.cod').write_text(read('Decide'))
    ends = ordinary.replace('Ordinary','Parsing').replace('import "monad" Monad','import "monad" { Monad, Alternative }')+read('Ends')
    (w/'First.cod').write_text(ends)
    case('FirstUse',read('EndsUse'),'41')
    (w/'First.cod').write_text(ends.replace('return self.left()', 'return self.right()'))
    case('Last',read('EndsUse'),'0')
    (w/'First.cod').write_text(ends.replace('return self.left()', 'return helper(self)'))
    case('Unsupported',read('EndsUse'),error='name')
    (w/'First.cod').write_text(ends.replace('action left:[-> A] with Parsing','action left:[-> A] with Another').replace('export type Parsing;', 'export type Parsing; type Another;'))
    case('WrongField',read('EndsUse'),error='no completed body')
    shutil.copy(here/'native/Base.cod',w)
    provider = 'import "monad" Alternative\nusing "./Base.cod" Family\n'+read('Ends').replace('Parsing','Family')
    for side,slot in [('FirstSide','left'),('LastSide','right')]:
        (w/(side+'.cod')).write_text(provider.replace('self.left()', 'self.'+slot+'()'))
        (w/('Use'+side+'.cod')).write_text(read('Use').replace('FirstSide',side))
    for i in range(2):
        order = ['FirstSide','LastSide'][::1-2*i]
        main = ''.join(f'using "./Use{n}.cod" observe{n}\n' for n in order)
        main += 'using symbol "std:io" @print;\n'
        main += ''.join(f'behave @print(observe{n}());\n' for n in order+[order[0]])
        case('Worlds'+str(i),main,['17 31 17','31 17 31'][i])
        conflict = read('Use').replace('using "./FirstSide.cod" Alternative',
            '\n'.join(f'using "./{name}.cod" Alternative' for name in order))
        case('Conflict'+str(i),conflict,error='multiple selected knowhow')
        case('Idle'+str(i),conflict.split('    action chosen')[0]+'    return left()\n}\n',error='multiple selected knowhow')
    shutil.copy(here.parent/'transfer-manifest/authoring/reject/Reject.cod',w)
    case('PacketStep',read('Packets'),'1011 1012 1111 103 1031 1032')
    case('PacketDirect',read('Packets').replace('using "./OneBind.cod" link','using "monad" (>>=)').replace('link(keep(size),take)','keep(size) >>= take'),'1011 1012 1111 103 1031 1032')

with TemporaryDirectory() as tmp:
    w=Path(tmp)/'client'
    sp.run(['bash',prior/'prefix.sh',tool,w],check=True)
    compiler=w/'bin/cod-booter'
    (w/'lib/cod/monad/__modu__.cod').write_text(old('Monad'))
    for name in ['Identity','Twice','OneBind','Triple']:
        shutil.copy(prior/'native'/(name+'.cod'),w)
    shutil.copy(contract/'PolicyTypes.cod',w)
    (w/'Counted.cod').write_text((contract/'Counted.cod').read_text()+'export type Empty;\n')
    cases()
    print(len(seen)-len(failed),'programs in three modes')
    if failed or wanted-seen:
        sys.exit(str(failed)+' '+str(wanted-seen))
