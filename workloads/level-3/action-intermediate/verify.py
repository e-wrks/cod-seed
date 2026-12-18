"""Recreate complete clients in private roots. Validate all three commands."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
from tempfile import mkdtemp
import os
import resource
import runpy
import shutil
import sys

import cases as c
from cases import level, one, receive, factor, forward, bind

assert __debug__
resource.setrlimit(resource.RLIMIT_STACK,(64 << 20,resource.getrlimit(resource.RLIMIT_STACK)[1]))
work = Path(sys.argv[1]).resolve()
out = Path(mkdtemp(prefix='observed-',dir=work))
print('Evidence',out,flush=True)
root = level.parents[1]
base, trial = [work/name/'build/bin/cod-booter' for name in ('base','trial')]
first, checked = [root/name/'bin/cod-booter' for name in ('build','build/checked')]
ordinary = c.migrate((level/'generic-action-architecture/native/Ordinary.cod').read_text())
monad = c.migrate((level/'native-action-bind/native/Monad.cod').read_text())
pricing = ordinary.replace('Ordinary','Pricing').replace('Bound','PriceBound')


def profile(tool, name):
    home = out/name
    (home/'bin').mkdir(parents=True)
    shutil.copy2(tool,home/'bin/cod-booter')
    (home/'bin/clang').symlink_to((trial.parent/'clang').resolve())
    shutil.copytree(work/'trial/booter/library', home/'lib/cod')
    for path in (work/'trial/build/lib').glob('*.a'):
        (home/'lib'/path.name).symlink_to(path.resolve())
    (home/'lib/cod/monad/__modu__.cod').write_text(monad)
    return home/'bin/cod-booter'


before, private = profile(base,'before'),profile(trial,'private')
generic = 'generic call instantiation'
need = 'this scalar symbol supply is unproved'
wrong = 'operand checking failed (code 2)'
exit_error = 'this checked exception must be caught'
absent = 'no selected knowhow implementation'
active = dict(Active='41 42 99',Late='41 42 99',Saved='41 42 99',Skip='41 42 7',
              Missing=('23:15','no installed here symbol'),Erased=('12:5',wrong))
moved = '1 10 20 10 20 30 238 30 74 30 238'


def controls():
    scalar = dict(runpy.run_path(str(level/'bind-lifetime/cases.py'))['sources']())['miniScalarBind']
    for tag,tool in [('First',first),('Checked',checked),('Base',base),('Trial',trial)]:
        installed = tool in (first,checked)
        for name,text in c.active():
            if name=='Erased' and not installed:
                assert c.migrate(text)==c.migrate(dict(c.active())['Saved'])
                continue
            yield tool,tag+name,text if installed else c.migrate(text),active[name]
        answers = dict(Discard='7',Idle='',Outer='7',Direct='7',Join='1150',JoinIdle='',JoinMissing=('22:1',need))
        if tool!=trial:
            answers.update({name:('19:20',generic) for name in ('Discard','Idle','Outer')})
        if tool==base:
            answers['JoinMissing']='0'  # the observed lost need on the private baseline
        for name,text in c.installed():
            yield tool,tag+name,text if installed else c.migrate(text),answers[name]
        if not installed:
            yield tool,tag+'Scalar',scalar,'20'
            ship = level/'action-syntax-and-pcl/clients/shipment.cod'
            yield tool,tag+'Shipment',c.migrate(ship.read_text()),(level/'native-action-bind/shipping/expected').read_text()
    yield before,'Earlier',forward,('30:5',generic)
    yield private,'Legacy', (c.here/'Picker.cod').read_text(), ('6:35','source read failed')


def trials():
    trace = dict(Forward='1 10 20 30 1150',Lost=('37:1',need),Moved=moved,Drop='1 10 20 7',
                 Local='1 10 20 30 1150',Need=('36:1',need),NoCall='1 10 20',Erase=('34:5',wrong),
                 Wrong=('22:5',wrong),NoHead=('6:5','source read failed'))
    for name,text in c.probes():
        yield name,text,trace[name]
    ready = one(one(forward,bind,'    action z = pick();'),'action saved = bound();','action saved = k(z);')
    yield 'Ready',ready,'10 1 20 30 1150'
    yield 'ReadyLost',one(ready,factor,''),('37:1',need)
    yield 'Construction',c.construction_supply(),('41:1',need)
    yield 'Annotated',one(forward,'action saved = bound();','action saved:[-> UInt64] with Pricing in g = bound();'),'1 10 20 30 1150'
    bits = one(forward,'action saved = bound();','val identity <- bound();')
    yield 'Bits',one(bits,'behave @print(saved())','behave @print(identity)'),('34:5',wrong)
    yield 'WriteLimit',one(c.live(),'    const ref source = make Pick in g { f = other };\n    picker.f = source.f;', '    picker.f = other;'),('38:5',wrong)
    yield 'Implicit',one(receive('return 7:UInt64'),bind,'    action bound = picker >>= receiver;'),('32:20','selected callable has no supported native import signature')
    yield 'Ambient',one(receive('return f()'),bind,bind+'\n'+factor),'1 10 20 30 1150'
    yield 'Live32',c.live(32),moved
    yield 'Prepared',c.immediate(),'5 1 10 20 7 10 20 7'
    yield 'Restore',receive('effect @factor <- 2:UInt64; return f()').replace(bind,bind+'\n'+factor).replace(
        '    behave @print(bound());','    behave @print(bound());\n    behave @print(x());'),'1 10 20 30 230 30 1150'
    yield 'NoUse',one(receive('return f()'),'    behave @print(bound());',''),'1'
    yield 'Expired',one(receive('return f()'),bind,bind+'''
    {{
        effect @factor <- 10:UInt64;
        behave @print(bound())
    }};'''),('40:1',need)
    yield 'Guard',one(forward,'    action saved = bound();','''    action saved = bound();
    {{
        effect @factor <- 2:UInt64;
        behave @print(saved())
    }};'''),'1 10 20 30 230 30 1150'
    drop = receive('return 7:UInt64')
    yield 'Promise',one(drop,'action k:[action[-> UInt64] with Pricing','action k:[action[-> UInt64] with Ordinary'),('31:5',wrong)
    other = one(drop,'type Pricing;', 'type Pricing;\ntype Alternate;')
    other = one(other,'f:[-> UInt64] with Pricing in G)', 'f:[-> UInt64] with Alternate in G)')
    yield 'DistinctLater',one(other,'action k:[action[-> UInt64] with Pricing', 'action k:[action[-> UInt64] with Alternate')+c.later,('33:20',wrong)
    yield 'NestedWrong',one(other,'action pick:[-> action[-> UInt64] with Pricing','action pick:[-> action[-> UInt64] with Alternate'),('31:5',wrong)
    code = one(drop,'    const ref receiver = make Forward in g','    own region o:Arena <- make region {};\n    const ref receiver = make Forward in o')
    yield 'DifferentOwnerLater',one(code,'in g -> UInt64] with Ordinary in g','in o -> UInt64] with Ordinary in o')+c.later,('33:20','operand checking failed (code 6)')
    code = one(forward,'own region g:Arena','own region o:Arena <- make region {};\n    own region g:Arena')
    yield 'WrongField',one(one(code,'make Scale in g','make Scale in o'),'in g = r;','in o = r;'),('29:24','operand checking failed (code 6)')
    dead = one(forward.split(factor)[0],'proc demo() -> void', 'proc escape(anchor:const Scale in G) -> action[-> UInt64] with Pricing in G ∀[owner G]')
    yield 'Escape',dead+'    return saved\n}\n',('35:5','operand checking failed (code 5)')
    code = one(forward,'    const ref r = make Scale','    const ref r:const Scale in g = make Scale')
    yield 'Readonly',one(code,'    action x:', '    (r.n <- 1:UInt64):void;\n    action x:'),('27:6','operand checking failed (code 7)')
    direct = one(one(receive('return f()'),bind,'    action z = pick();'),'bound()', 'k(z)')
    yield 'DirectMissing',direct,('36:1',need)
    yield 'DirectTen',one(direct,'    behave @print(k(z));',factor+'    behave @print(k(z));'),'10 1 20 30 1150'
    again = c.recompose()
    yield 'Absent',again,('40:20',absent)
    yield 'FamilyOnly',one(again,'type Pricing;','using "./Pricing.cod" Pricing;'),('40:20',absent)
    available = one(again,'type Pricing;', 'using "./Pricing.cod" { Pricing, Monad as Special }')
    yield 'Present',available,'1 10 20 30 1151'
    yield 'Unsupplied',one(available,factor,''),('42:1',need)
    for who,marker,site in [('pick','10 11','38:19'),('drop','10 20 21','38:19'),
                            ('inner','10 20 30 31','38:19'),('saved','10 20 30 31','40:19')]:
        code = c.failure(who)
        yield who+'Missing',code,(site,exit_error)
        yield who+'Caught',c.catch(code,'saved' if who=='saved' else 'bound'),'1 '+marker+' 77 41'
    yield 'LostExit',one(c.failure('saved'),'-> action[-> UInt64] with Pricing throwing Failure in G ∀',
                         '-> action[-> UInt64] with Pricing in G ∀'),('26:5',wrong)
    skip = one(c.failure('inner'),'    effect @factor <- 10:UInt64; return f()','    return 7:UInt64')
    skip = one(one(skip,'-> UInt64 throwing Failure ∀','-> UInt64 ∀'),
               'UInt64] with Ordinary throwing Failure in g = receiver;','UInt64] with Ordinary in g = receiver;')
    yield 'SkipThrow',skip,'1 10 20 7'
    mismatch = one(skip,'f:[-> UInt64] with Pricing throwing Failure in G)','f:[-> UInt64] with Pricing in G)')
    yield 'WrongThrow',one(mismatch,'action k:[action[-> UInt64] with Pricing throwing Failure',
                           'action k:[action[-> UInt64] with Pricing'),('36:20',wrong)
    yield 'NoThrow',c.failure('saved').split(factor)[0]+'}\ndemo();\n','1 10 20'
    yield 'NoExit',one(c.failure('pick'),'in g] with Ordinary throwing Failure in g = picker;',
                       'in g] with Ordinary in g = picker;'),('34:5','operand checking failed (code 186)')
    reset = one(c.live(),'    action fresh = bound();','    action fresh = bound();\n    picker.f = saved;')
    yield 'Reset',one(one(reset,'119:UInt64','123:UInt64'),'37:UInt64','89:UInt64'),'1 10 20 10 20 30 246 30 178 30 246'
    for n in (2,10,13):
        yield 'Local'+str(n),receive(f'effect @factor <- {n}:UInt64; return f()'),f'1 10 20 30 {115*n}'
    mixed = c.transports()
    yield 'Transports',mixed,'1 10 20 30 1150 10 30 230'
    second = '    action other = pick >>= call;'
    yield 'Backwards',one(one(mixed,bind,''),second,second+'\n'+bind),'1 10 20 30 1150 10 30 230'
    yield 'MovedLost',one(c.live(),'    effect @factor <- 2:UInt64;',''),('48:1',need)
    # The continuation's independent owner formal needs the additional
    # readonly descriptor. The outer receiver has no declared owner here.
    separate = one(one(drop,'Forward[owner G]','Forward'),'proc (const Forward in G).(())','const proc Forward.(())')
    yield 'Independent',one(separate,'return 7:UInt64','effect @factor <- 10:UInt64; return f()'),'1 10 20 30 1150'
    yield 'IndependentLost',one(separate,'return 7:UInt64','return f()'),('36:1',need)


def suite():
    yield from controls()
    for name,src,result in trials():
        yield private,name,src,result
        if name in ('Forward','Lost','Moved','Drop','Local','Need','NoCall','Erase','Live32','Prepared','Restore',
                    'Independent','IndependentLost','pickCaught','dropCaught','innerCaught','savedCaught'):
            yield trial,'Library'+name,c.simple(src),result


def check(job):
    tool,label,src,result = job
    folder = out/label
    folder.mkdir()
    if label.endswith('Shipment'):
        originals = level/'action-syntax-and-pcl/clients'
        for item in originals.rglob('*.cod'):
            path = folder/item.relative_to(originals)
            path.parent.mkdir(exist_ok=True,parents=True)
            path.write_text(c.migrate(item.read_text()))
    path = folder/'Client.cod'
    path.write_text(src)
    if tool in (private,before):
        (folder/'Ordinary.cod').write_text(ordinary)
        (folder/'Pricing.cod').write_text(pricing)
    provider = folder/'output'
    provider.mkdir()
    bad = isinstance(result,tuple)
    for mode in ('--check-declarations','--emit-c-provider','--run'):
        cmd = [tool,mode,path]
        if mode=='--emit-c-provider':
            cmd.append(provider)
        p = run(cmd,text=True,capture_output=True)
        (folder/mode).write_text(str(p.returncode)+'\n'+p.stdout+p.stderr)
        why = label,mode,result,p.returncode,p.stdout,p.stderr
        if bad:
            at,message = result
            assert p.returncode in (1,2,8) and not p.stdout and f':{at}: error: {message}' in p.stderr,why
            assert not list(provider.iterdir()),why
            if label.endswith('Later') and mode!='--run':
                second = f':{len(src.splitlines())}:33: error:'
                assert p.stderr.find(second)>p.stderr.index(message) and 'return expects UInt64, got Int64' in p.stderr,why
        else:
            assert p.returncode==0 and not p.stderr,why
            if mode=='--run':
                assert p.stdout.split()==result.split(),why
                if label.endswith('Shipment'):
                    assert p.stdout==result,why
            elif mode=='--emit-c-provider':
                assert (provider/'cod_providers.c').is_file(),why
    return ('stop' if bad else 'pass')


if __name__=='__main__':
    jobs = list(suite())
    assert len({label for _,label,_,_ in jobs})==len(jobs)
    with ThreadPoolExecutor(int(os.environ.get('JOBS','4'))) as pool:
        counts = Counter(pool.map(check,jobs))
    print(counts,len(jobs)*3,'commands')
    from observe import observe
    observe(level,private,out,forward,{
        'Forward':('1 10 20 30 1150',4,64,0),'Drop':('1 10 20 7',4,64,0),'Local':('1 10 20 30 1150',4,64,0),
        'Live32':(moved,7,1048680,1),'Moved':(moved,7,1048680,1)})
