"""Link the actual clients, observe request sizes, and check the moved target."""
from suite import catalog,control,direct,inferred,movement,trace,prefix,v,replace_home,standard

from subprocess import run
root = v.root
level = v.c.here.parent
out = v.out

def observe(profile, label, src, expected, moves=0):
    folder = out/(profile+label)
    folder.mkdir()
    path = folder/'Client.cod'
    path.write_text(inferred(src))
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


observe('fixed','Duplicate',control,trace())
observe('trial','Duplicate',control,trace())
observe('trial','Direct',direct(catalog),prefix+[119,1190])
observe('trial','Nested',catalog,trace())
for width in (32,64):
    for name,source,result in [('Live',catalog,trace()),
                               ('Before',replace_home(catalog,True),trace(55,55,75)),
                               ('After',replace_home(catalog,False),trace()),
                               ('Rate',standard(catalog,False),trace())]:
        observe('trial',name+str(width),movement(source,width),result,1)
