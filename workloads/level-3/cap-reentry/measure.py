"""Link the real client and force the shop to move after its first use."""
from collections import Counter
import re
from subprocess import run
from bundles import (v, estimate, invoice, legacy, prices, amounts, growth, trace, present,
                     at_depth, cold, twice, fixed, here)

root=v.root
level=here.parent


def observe(profile,label,text,expected,move=False):
    folder=v.out/(profile+label)
    folder.mkdir()
    path=folder/'Client.cod'
    path.write_text(text)
    obj=folder/'client.o'
    run([v.tools[profile],path,obj],check=True)
    sections=run(['size','-A',obj],check=True,capture_output=True,text=True).stdout
    size=sum(int(row.split()[1]) for row in sections.splitlines() if row.startswith('.text '))
    assert size
    run([root/'.deps/llvm/bin/clang','-O1','-DTRACE_MOVES','-Wl,--wrap=mremap',
         '-Wl,--wrap=cod_lang_region_reserve',level/'fixity-expressions/observe_move.c',
         level/'action-invocation-and-dispatch/reserve.c',obj,root/'build/lib/libcod-runtime.a',
         '-o',folder/'go'],check=True)
    p=run([folder/'go'],capture_output=True,text=True,check=True,timeout=30)
    (folder/'trace').write_text(p.stdout+p.stderr)
    assert p.stdout.split()==list(map(str,expected)),(label,p)
    log=p.stderr.splitlines()
    assert set(log[:-1]) <= {'move','large move'} and log.count('large move')==int(move),(label,p)
    assert log[-1].startswith('requests ')
    print(profile,label,len(text.splitlines()),size,log[-1],'large moves',int(move),flush=True)
    return tuple(map(int,log[-1].split()[1:4:2]))


def procedures(label):
    obj=v.out/('trial'+label)/'client.o'
    symbols=run(['nm','-S','--defined-only',obj],check=True,capture_output=True,text=True).stdout
    sizes={s[3]:int(s[1],16) for row in symbols.splitlines()
           if len(s:=row.split())==4 and s[3].startswith('cod.proc.')}
    code=run(['objdump','-d',obj],check=True,capture_output=True,text=True).stdout
    calls=Counter(re.findall(r'\bcallq?\s+\w+ <(cod\.proc\.\d+)>',code))
    print(label,len(sizes),sorted((name,size,calls[name]) for name,size in sizes.items()))
    return sorted((size,calls[name]) for name,size in sizes.items())


if __name__=='__main__':
    for label,src,expected in [('Invoice',invoice,prices()),('Estimate',estimate,amounts())]:
        earlier=observe('checked',label,legacy(src),expected)
        actual=observe('trial',label,src,expected)
        control=observe('trial',label+'Concrete',fixed(src),expected)
        assert actual==earlier==control
        shared=procedures(label)
        concrete=procedures(label+'Concrete')
        if label=='Estimate':
            assert len(shared)==6 and len(concrete)==7
            # Two outer calls, two in Estimate and both Bundle children.
            helper, = [size for size,count in shared if count==6]
            assert (helper,2) in concrete and (helper,4) in concrete
        else:
            assert shared==concrete and len(shared)==5
            assert sum(count==7 for size,count in shared)==1
        for n in (0,1,64):
            requests,allocated=observe('trial',label+'Cold'+str(n),trace(cold(at_depth(src,n))),[1])
            assert (requests,allocated)==(actual[0]+n-2,actual[1]+40*(n-2))
    for width in (32,64):
        for label,src,expected in [
                ('Invoice',invoice,prices(traced=True)),('Both',twice(invoice),prices(traced=True,twice=True)),
                ('Estimate',estimate,amounts(traced=True)),('Early',present(local='early'),amounts(traced=True)),
                ('Five',present('Price','five','early'),amounts(local='five',traced=True)),
                ('Three',present('Price','three','early'),amounts(local='three',traced=True))]:
            observe('trial',label+str(width),growth(trace(src),width),expected,True)
