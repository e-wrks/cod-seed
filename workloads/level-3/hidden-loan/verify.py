"""Independently compare the ordinary and adapted callers with the finite model."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import resource
from subprocess import run
import sys
from tempfile import mkdtemp

import cases
import model
import runner

assert __debug__
resource.setrlimit(resource.RLIMIT_STACK,(64 << 20,resource.getrlimit(resource.RLIMIT_STACK)[1]))
work = Path(sys.argv[1]).resolve()
out = Path(mkdtemp(prefix='observations-',dir=work))
print('evidence',out,flush=True)
here = cases.here
root = here.parents[2]
modes = ('--check-declarations','--emit-c-provider','--run')


def text_size(path):
    lines = run(['size','-A',path],capture_output=True,text=True,check=True).stdout.splitlines()
    return next(int(line.split()[1]) for line in lines if line.startswith('.text '))


def record(folder,cmd,mode):
    p = run(cmd,capture_output=True,text=True)
    (folder/mode[2:]).write_text(str(p.returncode)+'\n'+p.stdout+p.stderr)
    return p


def rejected(job):
    label,src,site,message = job
    folder = out/label
    folder.mkdir()
    path = folder/'Slice.inc'
    path.write_text(src)
    directory = folder/'providers'
    directory.mkdir()
    for mode in modes:
        p = record(folder,[sys.executable,'-B',here/'runner.py',work,path,mode,directory],mode)
        reason = label,mode,p.returncode,p.stderr,p.stdout
        assert p.returncode==8 and not p.stdout and not list(directory.iterdir()),reason
        assert p.stderr.startswith(f'{site}: error: {message}'),reason
        assert p.stderr.count('error:') == 1+int(label.endswith('Later')),reason
        if label.startswith('Repeated'):
            assert '19:31: note: owner fixed here' in p.stderr,reason
        if label.endswith('Later'):
            assert f'{len(src.splitlines())}:33: error: later typed return' in p.stderr,reason
    return 'slice stop'


def linked(folder,tool,path,expected,moves,reservations):
    obj = folder/'client.o'
    run([tool,path,obj],check=True)
    observer = here.parent/'fixity-expressions/observe_move.c'
    counter = here.parent/'action-invocation-and-dispatch/reserve.c'
    run([root/'.deps/llvm/bin/clang','-O1','-DTRACE_MOVES','-Wl,--wrap=mremap',
         '-Wl,--wrap=cod_lang_region_reserve',observer,counter,obj,
         root/'build/lib/libcod-runtime.a','-o',folder/'go'],check=True)
    p = run([folder/'go'],text=True,capture_output=True,check=True)
    (folder/'linked').write_text(p.stdout+p.stderr)
    assert p.stdout.split()==expected.split(),(path,p.stdout,expected)
    trace = p.stderr.splitlines()
    assert trace[-1].startswith('requests ') and set(trace[:-1]) <= {'large move','move'},(path,trace)
    assert trace.count('large move')==moves,(path,trace)
    count,size = map(int,trace[-1].split()[1:4:2])
    if reservations is not None:
        assert (count,size)==reservations,(path,trace[-1],reservations)
    print(folder.name,'lines',len(path.read_text().splitlines()),'.text',text_size(obj),
          'large moves',moves,'requests',count,'bytes',size,flush=True)
    (folder/'go').unlink()
    obj.unlink()


def exercise(job):
    stage,name,src,result = job
    tool = work/stage/'build/bin/cod-booter'
    folder = out/(stage+'-'+name)
    folder.mkdir()
    path = folder/'Client.cod'
    path.write_text(src)
    directory = folder/'providers'
    directory.mkdir()
    bad = isinstance(result,tuple)
    for mode in modes:
        cmd = [tool,mode,path]
        if mode=='--emit-c-provider':
            cmd.append(directory)
        p = record(folder,cmd,mode)
        reason = name,stage,mode,result,p.returncode,p.stderr,p.stdout
        if bad:
            at,why = result
            assert p.returncode in (1,8) and f':{at}: error: {why}' in p.stderr,reason
            assert not p.stdout and not list(directory.iterdir()),reason
        else:
            assert p.returncode==0 and not p.stderr,reason
            if mode=='--emit-c-provider':
                assert (directory/'cod_providers.c').is_file(),reason
            if mode=='--run':
                assert p.stdout.split()==result.split(),reason
    if name.startswith(('Formal','Relay','LiveAlias')) and not bad:
        linked(folder,tool,path,result,1,None)
    elif name.startswith(('SplitMove','SharedMove')):
        moves = 16 if name.startswith('Shared') else 32
        # 32 caches plus 16 fresh leaves, and one or two growth requests per pair.
        linked(folder,tool,path,result,moves,(48+moves,48*16+moves*(1048576+16)))
    elif name in ('Split','Shared','RepeatedSlot'):
        linked(folder,tool,path,result,0,(48,48*16))
    elif name in ('Cancel','Publish','Fixed','Defer'):
        linked(folder,tool,path,result,0,None)
    return stage+(' stop' if bad else ' pass')


def suite():
    body,err = runner.check(work,cases.source)
    assert not err and body.endswith('}\n')
    yield from cases.native(body)
    for label,src,tail,answer in cases.valid():
        (out/(label+'.inc')).write_text(src)
        code,err = runner.check(work,src)
        assert not err,(label,err)
        assert src[:src.index('proc lookup')] in code
        if 'Move' in label:
            code = cases.region_width(code,int(label[-2:]))
        yield 'trial',label,code+tail,answer


if __name__=='__main__':
    model.check()
    print('checker .text',text_size(work/'base/build/receipts/check'))
    for stage in ('base','trial'):
        print(stage,'booter .text',text_size(work/stage/'build/bin/cod-booter'))
    tasks = list(suite())
    stops = []
    for name,src,site,why in cases.invalid():
        stops.extend(((name,src,site,why),(name+'Later',src+cases.later,site,why)))
    with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
        counts = Counter(pool.map(exercise,tasks))
        counts.update(pool.map(rejected,stops))
    print(counts,sum(counts.values())*len(modes),'commands')
