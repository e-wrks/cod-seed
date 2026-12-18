"""Compare procedure reuse and backing movement at both regional widths."""
from offers import v, source, installed, fixed, choice, standard, repeat, growth, independent
from subprocess import run

root=v.root
level=v.c.here.parent
out=v.out

def observe(profile, label, src, expected, moves=0):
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



for profile in ('reference','trial'):
    sections=run(['size','-A',v.tools[profile]],text=True,capture_output=True,check=True).stdout
    print(profile,'compiler .text',next(int(line.split()[1]) for line in sections.splitlines() if line.startswith('.text ')))

baseline=observe('reference','Concrete',fixed(source),standard)
for profile,label,src in [
        ('first','Earlier',installed(source)),('checked','Earlier',installed(source)),
        ('trial','Concrete',fixed(source)),('trial','Proposed',source),
        ('trial','Direct',choice(source,direct=True)),('trial','Retail',independent(False))]:
    actual=observe(profile,label,src,standard)
    assert actual==baseline,(baseline,actual)

for width in (32,64):
    for label,src,want in [
            ('Standard',source,standard),('Direct',choice(source,direct=True),standard),
            ('Reverse',choice(source,'sample.price','quoted'),[238,800,1190]),
            ('Retail',independent(False),standard)]:
        observe('trial',label+str(width),growth(repeat(src) if label!='Retail' else src,width),(want+[want[2]//5,want[1]//5] if label!='Retail' else want),1)

from collections import Counter
import re
for label in ('Concrete','Proposed','Direct','Retail'):
    obj=out/('trial'+label)/'client.o'
    symbols=run(['nm','-S','--defined-only',obj],check=True,capture_output=True,text=True).stdout
    sizes={s[3]:int(s[1],16) for row in symbols.splitlines()
           if len(s:=row.split())==4 and s[3].startswith('cod.proc.')}
    code=run(['objdump','-d',obj],check=True,capture_output=True,text=True).stdout
    calls=Counter(re.findall(r'\bcallq?\s+\w+ <(cod\.proc\.\d+)>',code))
    print(label,len(sizes),sorted((name,size,calls[name]) for name,size in sizes.items()))
    count={'Concrete':8,'Proposed':8,'Direct':7,'Retail':9}[label]
    assert len(sizes)==count,(label,sizes)
    profile=sorted((size,calls[name]) for name,size in sizes.items())
    if label=='Concrete': concrete=profile
    if label=='Proposed': assert profile==concrete,(profile,concrete)
