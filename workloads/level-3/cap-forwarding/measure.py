"""Count text, whole-run regional reservations and observed backing moves."""
from quotes import v, quote, earlier, concrete, read, local, priced_only, two_bodies, expected, after, growth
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

baseline=observe('reference','Concrete',concrete,expected)
for profile,label,src in [
        ('first','Earlier',earlier),('checked','Earlier',earlier),
        ('trial','Concrete',concrete),('trial','Local',local),
        ('trial','OneCap',priced_only()),('trial','TwoBodies',two_bodies()),
        ('trial','Proposed',quote)]:
    actual=observe(profile,label,src,expected)
    assert actual==baseline,(baseline,actual)

for width in (32,64):
    for name,src,want in [
            ('Kept',quote,expected),('Local',local,expected),
            ('Field',read(quote,True,False),expected),('Later',read(quote,True,True),after)]:
        observe('trial',name+str(width),growth(src,width),want,1)

# Count incoming direct calls to each local procedure. Identify the shared
# helper by its four call sites without relying on syntax node numbers.
from collections import Counter
import re
for label in ('Concrete','OneCap','TwoBodies','Proposed'):
    obj=out/('trial'+label)/'client.o'
    symbols=run(['nm','-S','--defined-only',obj],check=True,capture_output=True,text=True).stdout
    sizes={s[3]:int(s[1],16) for row in symbols.splitlines()
           if len(s:=row.split())==4 and s[3].startswith('cod.proc.')}
    code=run(['objdump','-d',obj],check=True,capture_output=True,text=True).stdout
    calls=Counter(re.findall(r'\bcallq?\s+\w+ <(cod\.proc\.\d+)>',code))
    [(entry,count)]=calls.most_common(1)
    assert len(sizes)==(6 if label=='TwoBodies' else 5)
    assert count==(4 if label=='Proposed' else 3),(label,calls)
    print(label,len(sizes),'procedures, most called',entry,count,'calls, bytes',sizes[entry])
