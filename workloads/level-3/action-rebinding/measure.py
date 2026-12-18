"""Compare equivalent client objects and link with the same native observers as afbe6ad."""
from clients import growth, inferred, orders, route, v, stops, plans
from subprocess import run

root=v.root
level=v.c.here.parent
out=v.out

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


def profile(form):
    return route(dict((name,src) for name,src,_ in plans(form))['Saved'],form)


for method in ('fresh','field'):
    observe('reference',method,route(orders,method),[22,52])
for method in ('fresh','field','local'):
    observe('trial',method,route(orders,method),[22,52])
    for width in (32,64):
        observe('trial',method+str(width),growth(profile(method),width),[22,52,21,33,34,58],1)

for width in (32,64):
    case=stops.catalog.replace('    action chooseQuote = chooseMarket();',
                               '    action chooseQuote = catalog.away;\n    chooseQuote = chooseMarket();')
    observe('trial','Catalog'+str(width),stops.movement(case,width),stops.trace(),1)
