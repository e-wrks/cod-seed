"""Use separate observer objects so the source and unmarked costs stay exact."""
from inputs import (bp, loans, link, use, concrete, line, one, ordinary, live,
                    trace, cases, draft, specialize, repeat, split, repeat_answer, split_answer)

tool = use('Observed')
link(tool,'Ordinary',loans.migrated(ordinary),live)
exact = link(tool,'Concrete',concrete,live)
assert exact == link(tool,'Closed',specialize(draft)[0],live)
for name, template, answer, chosen in cases():
    events = []
    for continuation in chosen:
        events.extend([1,10,11])
        if name == 'Twice':
            events.extend([10,11])
        if continuation:
            events.append(continuation)
    closed, _ = specialize(template)
    link(tool,name+'Trace',trace(closed),answer,events)
link(tool,'Cold',trace(one(concrete,line,'')),'41 49 0 41 49 1',[1,1])
for width in (32,64):
    link(tool,f'Moved{width}',bp.move(concrete,width,line),live,moves=2)

same, repeated = link(tool,'Repeat',specialize(repeat)[0],repeat_answer)
different, changed = link(tool,'Split',specialize(split)[0],split_answer)
assert repeated == changed and sum(different.values()) == sum(same.values()) + 1
print('procedure counts',sum(same.values()),sum(different.values()),
      'removed',list((same-different).elements()),'added',list((different-same).elements()))
link(tool,'SplitTrace',trace(specialize(split)[0]),split_answer,
     [1,10,11,30,10,11,30,1,10,11,20,10,11,20])
