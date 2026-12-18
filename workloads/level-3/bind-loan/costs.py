"""Separate the observer, real backing moves and uninstrumented costs."""
from loans import (alias,doubled,aliased,bp,one,ordinary,migrated,facade,direct,normal,client,invoke,plans,
                   sequence,mark,cancel,silent,preview,commit)
from observe import link

tool=facade('Linked','final')
link(bp.root/'build/checked/bin/cod-booter','Installed',ordinary,normal)
link(tool,'Ordinary',migrated(ordinary),normal)
link(tool,'Direct',direct,normal)
both,alloc=link(tool,'Bind',client,normal)
same=one(client,commit,commit.replace('change','plus'))
single,requests=link(tool,'Repeated',same,'50 49 49 50 49 49')
assert alloc==requests and not single-both and sum((both-single).values())==1
print('distinct continuation .text bytes',list((both-single).elements()))
for name,code,answer,visits in (
    ('Entries',mark(client),normal,[1,10,11,20,1,10,11,30]),
    ('Cold',mark(silent),'41 49 41 49',[1,1]),
    ('Abort',cancel(mark(client)),'91 41 49 49 91 41 49 49',[1,10,11]*2),
):
    link(tool,name,code,answer,visits)
    link(tool,'Swap'+name,one(code,plans,commit+'\n'+preview),answer,visits)
link(tool,"Subsequent",mark(sequence(client,"preview")),"50 50 49 50 50 50 49 50",[1,10,11,20,10,11,30]*2)
for width in (32,64):
    link(tool,'Plans'+str(width),bp.move(client,width,invoke),normal,moves=2)
    link(tool,'Receipt'+str(width),bp.move(direct,width,'    if (write)'),normal,moves=2)

# One or two receptions of the same action before either continuation.
for copy,answer in [(False,doubled),(True,aliased)]:
    tagged=one(mark(client),plans,'    ref saved = read();')
    tagged=one(tagged,'    mark(1:UInt64):void;\n','')
    tagged=one(tagged,'    ref saved = read();','    mark(1:UInt64):void;\n    ref saved = read();')
    tagged=alias(tagged.replace('preview()','plus(saved)').replace('commit()','change(saved)'),copy)
    start=[1]+[10,11]*(1 if copy else 2)
    link(tool,'Alias' if copy else 'TwoReceipts',tagged,answer,start+[20,30]+start+[30,30])
