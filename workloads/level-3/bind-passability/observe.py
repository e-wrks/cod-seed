"""Link the checked client objects. Count receiver visits independently of the result."""
from collections import Counter
from subprocess import run
from clients import (root,level,here,stage,spec,prepare,load,migrate,mixed,direct,
                     calls,retained,move,mark,fail,twocalls,local,concrete,linked,one,
                     together,distinct)


def link(tool,name,text,answer,visits=(),moves=0):
    path=prepare(tool,name,text)
    folder=path.parent
    obj=folder/'client.o'
    run([tool,path,obj],check=True)
    size=run(['size','-A',obj],capture_output=True,text=True,check=True)
    code=sum(int(line.split()[1]) for line in size.stdout.splitlines() if line.startswith('.text '))
    assert code
    extras=[]
    if visits:
        run([tool,'--check-declarations',path],check=True)
        run([tool,'--emit-c-provider',path,folder],check=True)
        extras=['-I',folder,folder/'cod_providers.c',here/'visit.c']
    run([root/'.deps/llvm/bin/clang','-O1','-DTRACE_MOVES','-Wl,--wrap=mremap',
         '-Wl,--wrap=cod_lang_region_reserve',level/'fixity-expressions/observe_move.c',
         level/'action-invocation-and-dispatch/reserve.c',obj,*extras,
         root/'build/lib/libcod-runtime.a','-o',folder/'go'],check=True)
    p=run([folder/'go'],capture_output=True,text=True,timeout=20,check=True)
    (folder/'trace').write_text(p.stdout+p.stderr)
    assert p.stdout.split()==answer.split(),(name,p)
    rows=p.stderr.splitlines()
    entered=[int(line.split()[1]) for line in rows if line.startswith('visit ')]
    assert entered==list(visits) and rows.count('large move')==moves,(name,p)
    assert rows[-1].startswith('requests ') and all(line in ('move','large move') or line.startswith('visit ')
                                                    for line in rows[:-1]),(name,p)
    print(name,'lines',len(text.splitlines()),'object .text',code,rows[-1],'moves',moves,
          'visits',entered,'answer',p.stdout.split(),flush=True)
    symbols=run(['nm','-S','--defined-only',obj],text=True,capture_output=True,check=True)
    procedures=Counter(int(row.split()[1],16) for row in symbols.stdout.splitlines() if 'cod.proc.' in row)
    return procedures,rows[-1]


if __name__=='__main__':
    tool=stage('Observe','trial',spec)
    client=mixed()
    link(tool,'Ordinary',migrate(load('Direct')),'1150 750')
    link(tool,'Inline',direct('(x >>= k) >>= h'),'1150 750')
    link(tool,'TwoHelpers',together(),'1150 750 1150 750')
    plain,a=link(tool,'SameFormal',distinct(explicit=False),'200 21 200')
    separate,b=link(tool,'TwoFormals',distinct(),'200 21 200')
    assert a==b and not plain-separate and sum((separate-plain).values())==1
    print('Additional procedure sizes',list((separate-plain).elements()))
    for label,source in (('Imported',client),('Local',local),('Concrete',concrete)):
        link(tool,label,source,'1150 750')
        link(tool,label+'Trace',mark(source),'1150 750',[1,10,11,20,30,10,11,20,30])
        link(tool,label+'Cold',mark(one(source,calls,'    behave @print(reader.saved)\n')),'1',[1])
        link(tool,label+'Failure',mark(fail(source)),'91 41',[1,10,11])
    for width in (32,64):
        link(tool,f'Bound{width}',move(client,width,calls),'1150 750',moves=1)
        link(tool,f'Retained{width}',move(retained,width,twocalls),'750 1190',moves=1)
        link(tool,f'Surviving{width}',move(linked,width,'    spare.past'),'9',moves=1)
        held=one(client,calls,'''    view selected := x();
    behave @print(report());
    spare.past <- 9:UInt64;
    behave @print(h(k(selected)))
''')
        link(tool,f'Across{width}',move(held,width,'    spare.past'),'750 1190',moves=1)
