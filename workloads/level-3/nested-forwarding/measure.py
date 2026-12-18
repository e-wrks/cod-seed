"""Link the real native calls against the existing reserve and move observers."""
from pathlib import Path
from subprocess import run
from tempfile import mkdtemp
import resource
import sys

import cases as c

assert __debug__
resource.setrlimit(resource.RLIMIT_STACK,(64 << 20,resource.getrlimit(resource.RLIMIT_STACK)[1]))
root = c.here.parents[1].parent
level = c.here.parent
work = Path(sys.argv[1]).resolve()
out = Path(mkdtemp(prefix='linked-',dir=work))
print(out,flush=True)


def observe(profile, label, src, expected, moves=0):
    folder = out/(profile+label)
    folder.mkdir()
    path = folder/'Client.cod'
    path.write_text(c.inferred(src) if profile=='fixed' else src)
    obj = folder/'client.o'
    tool = work/profile/'build/bin/cod-booter'
    run([tool,path,obj],check=True)
    sections = run(['size','-A',obj],check=True,capture_output=True,text=True).stdout
    text = sum(int(row.split()[1]) for row in sections.splitlines() if row.startswith('.text '))
    assert text
    run([root/'.deps/llvm/bin/clang','-O1','-DTRACE_MOVES','-Wl,--wrap=mremap',
         '-Wl,--wrap=cod_lang_region_reserve', level/'fixity-expressions/observe_move.c',
         level/'action-invocation-and-dispatch/reserve.c',obj,root/'build/lib/libcod-runtime.a',
         '-o',folder/'go'],check=True)
    p=run([folder/'go'],capture_output=True,text=True,check=True)
    (folder/'trace').write_text(p.stdout+p.stderr)
    log=p.stderr.splitlines()
    assert p.stdout.split()==list(map(str,expected)),(label,p)
    assert set(log[:-1]) <= {'move','large move'} and log.count('large move')==moves,(label,p)
    assert log[-1].startswith('requests ')
    print(profile,label,len(src.splitlines()),text,log[-1],moves,flush=True)
    return log[-1]


for profile in ('trial','fixed'):
    answer=c.trace()
    regular=observe(profile,'Plain',c.market,answer)
    for depth in (1,2,8):
        assert observe(profile,'Relay'+str(depth),c.through(c.market,depth),answer)==regular
    assert observe(profile,'Inline',c.inline(c.through(c.market,2)),answer)==regular
    for width in (32,64):
        observe(profile,'Moved'+str(width),c.move(2,width),[1,9,2]+c.quote(0,0,10,119)+c.trace(price=119)[7:],1)
