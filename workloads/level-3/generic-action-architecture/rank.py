"""Compare native overloads with literal, direct and transitive written sets.

The graph is an independent reference. Only the compiler selects the overload.
"""
from pathlib import Path
import subprocess as sp
import sys
import tempfile

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent/'action-contracts'))
from world import close, parser, monad, alternative, heads

tool = Path(sys.argv[1]).resolve()
base = here.parent/'action-contracts/rank'
recover = ('Extra','Recover')
expanded = close(recover,{**heads, recover:(parser,)})
assert expanded == {recover,parser,monad,alternative}
assert parser not in close(monad,heads) | close(alternative,heads)

def read(name):
    return (base/(name+'.cod')).read_text()


def test(label, client, expected):
    (w/'Client.cod').write_text(client)
    for mode in ['--check-declarations','--emit-c-provider','--run']:
        p = sp.run([tool,mode,'Client.cod']+(['.'] if mode=='--emit-c-provider' else []),
                   cwd=w,text=True,capture_output=True)
        if expected.isdigit():
            ok = p.returncode==0 and p.stdout.split()==([expected] if mode=='--run' else [])
        else:
            ok = p.returncode in (1,2,8) and expected in p.stderr
        if not ok:
            sys.exit(f'{label} {mode} {p.returncode} {p.stdout} {p.stderr[:300]}')
    print(label,expected)


with tempfile.TemporaryDirectory() as tmp:
    w = Path(tmp)
    (w/'Heads.cod').write_text(read('Heads').replace('Parser[M] {','Parser[M] where [Monad[M], Alternative[M]] {')+'''
export knowhow Recover[M] where [Parser[M]] {
    export proc repair(a:const M in G, b:const M in R) -> UInt64 where [const owner G, const owner R]
}
''')
    (w/'Rules.cod').write_text(read('Rules').replace('Alternative, Parser','Alternative, Parser, Recover')+'''
export knowhow Recover[Policy] {
    export proc repair(a:const Policy in G, b:const Policy in R) -> UInt64 where [const owner G, const owner R] {
        return a.code + @trace
    }
}
''')
    (w/'Trace.cod').write_text(read('Trace'))
    caller = read('Caller').replace('Alternative, Parser','Alternative, Parser, Recover')
    header,first,second = read('Select').replace('ordinary, retry','ordinary, retry, Recover, repair').split('export proc ')
    for i in range(2):
        for label,req in [('literal','Recover[M]'),('edge','Recover[M], Parser[M]'),
                          ('full','Recover[M], Parser[M], Monad[M], Alternative[M]')]:
            methods = [first,second.replace('Parser[M]',req).replace('retry(a,b)','repair(a,b)')]
            (w/'Select.cod').write_text(header+''.join('export proc '+m for m in methods[i:]+methods[:i]))
            test(label+str(i),caller,'71')
        test('missing'+str(i),caller.replace('effect @trace <- 30:UInt64;', ''),'symbol supply is unproved')
        test('parents'+str(i),caller.replace(', Recover }',' }'),'41')
        test('absentParent'+str(i),caller.replace('Alternative, Parser, Recover','Parser, Recover'),'41')
        methods = [first,second]
        (w/'Select.cod').write_text(header+''.join('export proc '+m for m in methods[i:]+methods[:i]))
        test('parser'+str(i),caller,'71')
        test('noParser'+str(i),caller.replace(', Parser, Recover }',' }'),'41')
    complete=(w/'Heads.cod').read_text()
    (w/'Heads.cod').write_text(complete.replace(' where [Monad[M], Alternative[M]]',''))
    test('independent',caller,'ambiguous ordinary')
