"""Observe procedure reuse, caller text sizes and reservation counts."""
from orders import v, earlier, draft, concrete, totals, effect_free, rates, through
from collections import Counter
import re
from subprocess import run

root=v.root
level=v.c.here.parent
out=v.out

def observe(profile, label, src, expected):
    folder = out/(profile+label)
    folder.mkdir()
    path = folder/'Client.cod'
    path.write_text(src)
    obj = folder/'client.o'
    tool = v.tools[profile]
    run([tool,path,obj],check=True)
    sections = run(['size','-A',obj],check=True,capture_output=True,text=True).stdout
    text = sum(int(row.split()[1]) for row in sections.splitlines() if row.startswith('.text '))
    assert text
    run([root/'.deps/llvm/bin/clang','-O1','-Wl,--wrap=cod_lang_region_reserve',
         level/'action-invocation-and-dispatch/reserve.c',obj,root/'build/lib/libcod-runtime.a',
         '-o',folder/'go'],check=True)
    p=run([folder/'go'],capture_output=True,text=True,check=True)
    (folder/'trace').write_text(p.stdout+p.stderr)
    log=p.stderr.splitlines()
    assert p.stdout.split()==list(map(str,expected)),(label,p)
    assert len(log)==1,(label,p)
    assert log[-1].split()[:4]==["requests","2","bytes","16"]
    print(profile,label,len(src.splitlines()),text,log[-1],flush=True)
    return log[-1]


for profile in ('reference','trial'):
    sections=run(['size','-A',v.tools[profile]],text=True,capture_output=True,check=True).stdout
    print(profile,'compiler .text',next(int(line.split()[1]) for line in sections.splitlines() if line.startswith('.text ')))

baseline=observe('reference','Concrete',concrete(),totals)
for profile,label,src in [
        ('first','Earlier',earlier),('checked','Earlier',earlier),
        ('trial','Concrete',concrete()),('trial','Proposed',draft),
        ('trial','Free',effect_free(draft)),('trial','Forward',through(draft))]:
    actual=observe(profile,label,src,rates if label=='Free' else totals)
    assert actual==baseline,(baseline,actual)

for label in ('Concrete','Proposed','Free','Forward'):
    obj=out/('trial'+label)/'client.o'
    symbols=run(['nm','-S','--defined-only',obj],check=True,capture_output=True,text=True).stdout
    sizes={s[3]:int(s[1],16) for row in symbols.splitlines()
           if len(s:=row.split())==4 and s[3].startswith('cod.proc.')}
    code=run(['objdump','-d',obj],check=True,capture_output=True,text=True).stdout
    calls=Counter(re.findall(r'\bcallq?\s+\w+ <(cod\.proc\.\d+)>',code))
    print(label,len(sizes),sorted((name,size,calls[name]) for name,size in sizes.items()))
    assert len(sizes)=={'Concrete':9,'Proposed':5,'Forward':6,'Free':5}[label]
    if label=='Concrete':
        # Two charge procedures have four callers each. Four order
        # procedures each have a single call and the same size.
        charges=[size for name,size in sizes.items() if calls[name]==4]
        singles=Counter(size for name,size in sizes.items() if calls[name]==1)
        assert len(charges)==2 and charges[0]==charges[1]
        charge=charges[0]
        order, = [size for size,count in singles.items() if count==4]
    elif label in ('Proposed','Free'):
        assert [calls[name] for name,size in sizes.items() if size==charge]==[2]
        assert [calls[name] for name,size in sizes.items() if size==order]==[4]
