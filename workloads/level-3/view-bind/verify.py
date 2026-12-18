"""Run real source checks, provider emission, hosted invocations and linked movement."""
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

import cases
import model
import reservations

assert __debug__
resource.setrlimit(resource.RLIMIT_STACK,(64 << 20,resource.getrlimit(resource.RLIMIT_STACK)[1]))
work = Path(sys.argv[1]).resolve()
out = Path(mkdtemp(prefix='observed-',dir=work))
root = cases.level.parents[1]
base, trial = [work/path/'build/bin/cod-booter' for path in ('base','trial')]
monad, ordinary = cases.adapted()
print('evidence',out,flush=True)


def profile(name,body,requirement):
    # Each bin looks up its own sibling library root.
    home = out/name
    (home/'bin').mkdir(parents=True)
    shutil.copy2(trial,home/'bin')
    (home/'bin/clang').symlink_to((trial.parent/'clang').resolve())
    shutil.copytree(work/'trial/booter/library',home/'lib/cod')
    for path in (work/'trial/build/lib').glob('*.a'):
        (home/'lib'/path.name).symlink_to(path.resolve())
    (home/'lib/cod/monad/__modu__.cod').write_text(requirement)
    (home/'Ordinary.cod').write_text(body)
    return home/'bin/cod-booter'


adapted = profile('adapted',ordinary,monad)
value = profile('value',ordinary.replace('view const A','A'),monad.replace('view const A','A'))
named = profile('named',ordinary.replace('return self.next(self.first())',
                                          'view item := self.first(); return self.next(item)'),monad)
view_limit = 'lexical record is outside'
generic_limit = 'generic call instantiation'
bad_type = 'operand checking failed (code 2)'
readonly = 'operand checking failed (code 7)'
negative = dict(DifferentActions=('31:19',bad_type),DifferentBind=('31:20',bad_type),
                BadResult=('28:5',bad_type),Bits=('15:5',readonly),Target=('15:5',readonly),
                Regional=('9:26',view_limit),Slot=('19:5','operand checking failed (code 5)'),
                Access=('29:5',readonly),Allocate=('12:23','const owner cannot supply allocation'),
                DifferentOwner=('25:5',bad_type),WrongInputOwner=('26:5',bad_type))


def suite():
    controls = dict(runpy.run_path(str(cases.level/'bind-lifetime/cases.py'))['sources']())
    for tag,tool in (('base',base),('test',trial)):
        for label,result in [('mini',('10:18',view_limit)),('miniBind',('15:20',generic_limit)),
                             ('scalarMini','2'),('miniOrdinary','2'),('miniScalarBind','20')]:
            yield tool,tag+label,controls[label],result
    for form,site in [('Ordinary','12:35'),('Producer','24:18'),('Actions','24:18'),('Pair','20:18')]:
        yield base,'base'+form,cases.client(form),(site,view_limit)
    for form in cases.forms:
        tool = adapted if form=='Bind' else trial
        for mutable in (False,True):
            tag = form+('Write' if mutable else 'Read')
            answer = '115 75' if mutable else '118 12'
            yield tool,tag,cases.client(form,write=mutable),answer
            yield tool,tag+'Trace',cases.client(form,write=mutable,trace=True), '1 10 20 '+' 10 20 '.join(answer.split())
            yield tool,tag+'Cancel',cases.client(form,write=mutable,fail=True),'1 10 11 91 41'
            if not mutable:
                yield tool,tag+'Equal',cases.client(form,equal=True),'112 12'
            if form in ('Actions','Ordinary','Producer'):
                yield tool,tag+'Live',cases.client(form,write=mutable,reverse=True),' '.join(reversed(answer.split()))
            if form in ('Actions','Bind','Pair','Ordinary') and mutable:
                for width in (32,64):
                    live = form in ('Actions','Ordinary')
                    yield tool,tag+'Move'+str(width),cases.client(form,write=True,reverse=live,width=width),('75 115' if live else answer)
    for name,src in cases.negatives():
        tool = adapted if name.endswith('Bind') else trial
        yield tool,name,src,negative[name]
        if name in ('Bits','Target','Slot','DifferentBind'):
            yield tool,name+'Later',src+cases.later,negative[name]
    yield adapted,'Dual',cases.dual(False),'118 12 115 75'
    yield adapted,'DualReverse',cases.dual(True),'115 75 118 12'
    x = cases.client('Bind')
    yield value,'ByValue',x,('27:20',bad_type)
    yield named,'NamedBody',x,('27:20','operand checking failed (code 186)')
    yield adapted,'Head',x.replace('{ Ordinary, Monad }','Ordinary'),('27:20','no selected knowhow')
    yield adapted,'MissingParent',x.replace('[owner G] <: Ordinary','[owner G]'),('25:5',bad_type)
    yield adapted,'MutableInput',x.replace('view const Hit[g]','view Hit[g]'),('26:5',bad_type)
    yield adapted,'ExtraWord',x.replace('val saved:UInt64,','val saved:UInt64, val extra:UInt64,').replace(
        'self.saved -> saved','self.saved -> saved, 7:UInt64 -> extra'),('27:20',generic_limit)
    yield adapted,'Split',x.replace('    const ref inspector = make Inspect in g { spare = spare };','''    own region e:Arena <- make region {};
    const ref other = make Tree in e { past <- 3:UInt64 };
    const ref inspector = make Inspect in e { spare = other };''').replace(
        '[view const Hit[g] -> UInt64] with Ordinary in g','[view const Hit[e] -> UInt64] with Ordinary in e'),('29:20','operand checking failed (code 6)')
    yield trial,'Bare',cases.seed.replace('[owner G] <: Ordinary',''),('12:35','no such field')
    yield trial,'Direct',cases.client('Actions').replace('view first := x()', 'view first := reader()'),('26:19','operand checking failed (code 11)')
    yield trial,'ConstComposite',cases.client('Pair',write=True).replace('proc invoke(self:Work','proc invoke(self:const Work'),('25:5',readonly)
    write = cases.client('Bind',write=True)
    yield adapted,'Writable',write.replace('ref reader =','ref reader:const Reader in g ='),('30:5',readonly)
    yield adapted,'ConstInput',x.replace('ref reader =','ref reader:const Reader in g =').replace('    reader.chosen = original;',''),'118 118'
    yield adapted,'Swapped',write.replace('spare = spare','spare = original'),'15 175'
    yield adapted,'Reversed',write.replace('item.root is self.spare','self.spare is item.root'),'115 75'
    yield adapted,'Mutation',write.replace('x >>= k;', 'x >>= k;\n    reader.saved <- 9:UInt64;'),'195 75'
    need = write.replace('region Arena','val symbol @price:UInt64;\nregion Arena').replace('return tag','return @price + tag')
    yield adapted,'Missing',need,('37:1','this scalar symbol supply is unproved')
    yield adapted,'Late',need.replace('x >>= k;', 'x >>= k;\n    effect @price <- 10:UInt64;'),'125 85'
    fault = cases.checked(cases.client('Bind',trace=True))
    yield adapted,'Checked',fault,'1 10 11 77 41'
    unhandled = cases.one(fault, """    try { (pending <- bound()):void }
    catch (bad:const Unavailable) { behave @print(bad.n) };""","    (pending <- bound()):void;")
    yield adapted,'Unhandled',unhandled,('36:17','this checked exception must be caught')
    # An earlier pass blocks the exit check if an independent return is invalid.
    yield adapted,'BlockedExit',unhandled+cases.later,('40:33','operand checking failed (code 10)')
    for i,(values,forward,reverse,_) in enumerate(model.schedules()):
        for tag,tool,form,live,expected in [('Flow',adapted,'Bind',False,forward),('Live',trial,'Actions',True,reverse)]:
            src = cases.schedule(cases.client(form,write=True,reverse=live),values)
            yield tool,tag+str(i),src,' '.join(map(str,expected))


def link(folder,tool,path,answer,move):
    obj = folder/'client.o'
    run([tool,path,obj],check=True)
    size = run(['size','-A',obj],check=True,capture_output=True,text=True)
    text = sum(int(row.split()[1]) for row in size.stdout.splitlines() if row.startswith('.text '))
    assert text
    if move:
        observer = cases.level/'fixity-expressions/observe_move.c'
        run([root/'.deps/llvm/bin/clang','-O1','-DTRACE_MOVES','-Wl,--wrap=mremap',observer,
             obj,root/'build/lib/libcod-runtime.a','-o',folder/'go'],check=True)
        p = run([folder/'go'],capture_output=True,text=True,check=True)
        log = p.stderr.splitlines()
        assert p.stdout.split() == answer.split() and set(log) <= {'move','large move'} and log.count('large move')==1, (path,p)
        (folder/'trace').write_text(p.stdout+p.stderr)
        (folder/'go').unlink()
    obj.unlink()
    print(folder.name,'lines',len(path.read_text().splitlines()),'.text',text,'moves',int(move),flush=True)


def check(job):
    tool,label,src,result = job
    folder = out/label
    folder.mkdir()
    path = folder/'Client.cod'
    path.write_text(src)
    if tool in (adapted,value,named):
        shutil.copyfile(tool.parents[1]/'Ordinary.cod',folder/'Ordinary.cod')
    provider = folder/'output'
    provider.mkdir()
    bad = isinstance(result,tuple)
    for mode in ('--check-declarations','--emit-c-provider','--run'):
        cmd = [tool,mode,path]
        if mode == '--emit-c-provider':
            cmd.append(provider)
        p = run(cmd,text=True,capture_output=True)
        (folder/mode).write_text(str(p.returncode)+'\n'+p.stdout+p.stderr)
        why = label,mode,result,p.returncode,p.stdout,p.stderr
        if bad:
            at,message = result
            assert p.returncode in (1,8) and not p.stdout and f':{at}: error: {message}' in p.stderr,why
            assert not list(provider.iterdir()),why
            if label.endswith('Later') and mode!='--run':
                second = f':{len(src.splitlines())}:33: error:'
                assert p.returncode==8 and p.stderr.find(second)>p.stderr.index(message) and 'return expects UInt64, got Int64' in p.stderr,why
        else:
            assert p.returncode==0 and not p.stderr,why
            if mode=='--run':
                assert p.stdout.split()==result.split(),why
            elif mode=='--emit-c-provider':
                assert (provider/'cod_providers.c').is_file(),why
    if label.endswith(('Read','Write','Move32','Move64')):
        link(folder,tool,path,result,'Move' in label)
    return ('base' if tool==base else 'trial','stop' if bad else 'pass')


if __name__=='__main__':
    model.check()
    jobs = list(suite())
    assert len({label for _,label,_,_ in jobs})==len(jobs)
    with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
        counts = Counter(pool.map(check,jobs))
    print(counts,len(jobs)*3,'commands')
    reservations.observe(root,adapted,out,cases.client("Bind",write=True))
