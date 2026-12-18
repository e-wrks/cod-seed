"""Link the same caller with four ways of describing its requirements."""
from clients import historical, plain, nominal, source, both, more, free, v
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
    run([root/'.deps/llvm/bin/clang','-O1',
         '-Wl,--wrap=cod_lang_region_reserve',
        level/'action-invocation-and-dispatch/reserve.c',obj,root/'build/lib/libcod-runtime.a',
         '-o',folder/'go'],check=True)
    p=run([folder/'go'],capture_output=True,text=True,check=True)
    (folder/'trace').write_text(p.stdout+p.stderr)
    log=p.stderr.splitlines()
    assert p.stdout.split()==list(map(str,expected)),(label,p)
    assert len(log)==1,(label,p)
    assert log[-1].startswith('requests ')
    print(profile,label,len(src.splitlines()),text,log[-1],flush=True)
    return log[-1]


for profile in ('reference','trial'):
    sections=run(['size','-A',v.tools[profile]],text=True,capture_output=True,check=True).stdout
    print(profile,'compiler .text',next(int(line.split()[1]) for line in sections.splitlines() if line.startswith('.text ')))

expected=observe('reference','Nominal',nominal,[230,1150])
for profile,label,src,want in [
        ('first','Earlier',historical,[230,1150]),('checked','Earlier',historical,[230,1150]),
        ('reference','Plain',plain,[230,1150]),('trial','Nominal',nominal,[230,1150]),
        ('trial','Sample',source,[230,1150]),('trial','Empty',free,[115,115]),
        ('trial','Wider',both,[230,1150]),('trial','ReadsBoth',more,[230,1151])]:
    actual=observe(profile,label,src,want)
    assert actual==expected,(expected,actual)
