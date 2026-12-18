"""Observe actual calls and compare whole-client storage and object code."""
from widths import (bp,facade,client,explicit,promote,direct,wider,calls,idle,
                    outputs,one,observing,marker_failure,repeat,ordering)
from observe import link


def compare():
    installed=bp.root/'build/checked/bin/cod-booter'
    tool=facade('Observed','final')
    link(installed,'Direct',direct,outputs)
    link(installed,'Promote',promote,outputs)
    shared,requests=link(tool,'Shared',client,outputs)
    same=one(client,wider,'    action wider = single >>= small;')
    identical,control=link(tool,'SameInput',same,'42 42 400')
    assert requests==control and not identical-shared and sum((shared-identical).values())==1
    print('Extra procedure sizes',list((shared-identical).elements()))
    link(tool,'Promotion',explicit(client),outputs)
    for label in ('Normal','Reverse'):
        marked=observing(client)
        if label=='Reverse':
            marked=ordering(marked,(2,1,0))
        link(tool,label+'Cold',one(marked,calls,idle),'7',[1])
        link(tool,label+'Trace',marked,outputs,[1,10,11,21,10,11,20,12,20])
        link(tool,label+'Visits',repeat(marked),'1 42 355 4294967397 101',
             [1,10,11,21,10,11,20,12,20,10,11,20])
        link(tool,label+'Failure',marker_failure(marked),'91 41',[1,10,11])


if __name__=='__main__':
    compare()
