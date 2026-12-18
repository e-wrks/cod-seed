"""Run each complete caller through declarations, provider generation and hosting."""
from loans import (bp,facade,one,cases,migrated,proposal,legacy,only_increment,client,
    normal,attached,writable_call,change,read_alone,read,alias,doubled,aliased,direct,
    ordinary,sequence,replacement,silent,swapped,commit,preview,plans,invoke,readonly,wrong_owner,cancel)
from verify import verify,argument,access

receiver=('6:6','operand checking failed (code 4)')
action=('24:5','operand checking failed (code 186)')
cold='41 49 41 49'
cancelled='91 41 49 49 91 41 49 49'
ordinary_tools=(bp.root/'build/bin/cod-booter',bp.root/'build/checked/bin/cod-booter')
def controls():
    for tool in ordinary_tools:
        for label,src,expect in cases():
            yield tool,label,src,expect
        yield tool,'Published',proposal,('6:44','source read failed (code 7)')
        yield tool,'Historical',legacy,receiver
        yield tool,'ActionOnly',writable_call(),('27:5',action[1])
    base=facade('Old','base')
    for tool in (base,facade('Current','final')):
        for label,src,expect in cases():
            yield tool,label,migrated(src),expect
    yield base,'ActionOnly',migrated(writable_call()),('27:5',action[1])
    yield base,'Original',proposal,receiver
    yield base,'Private',client,receiver
    yield base,'OnlyProducer',client.split('data Add')[0],receiver
    yield base,'OnlyContinuation',only_increment(),action
    yield base,'NoUse',one(only_increment(),'    behave @print(change(old.value));\n',''),action
    yield base,'Direct',direct,receiver


def staged():
    tool=facade('Fixed','final')
    yield tool,'ActionOnly',migrated(writable_call()),normal
    yield tool,'Original',proposal,('26:5',argument)
    separate=one(one(client,'[owner G] <: Ordinary','[owner G]'),'data Add <:','data Pick <: Ordinary;\ndata Add <:')
    yield tool,'Separate',separate,('20:6','this module declaration is outside')
    yield tool,'Declaration',client.split('data Add')[0],''
    yield tool,'OnlyIncrement',only_increment(),'42 42 49 42 42 49'
    yield tool,'Read',read_alone,'50 49 49 50 49 49'
    yield tool,'Decls',attached,cold
    yield tool,'Direct',direct,normal
    inline=one(direct,'    ref saved = read();\n','').replace('(saved)','(read())')
    yield tool,'Inline',inline,normal
    yield tool,'Two',alias(direct),doubled
    yield tool,'Alias',alias(direct,True),aliased
    edits=one(direct,'    if (write)','    old.value <- 71:UInt64;\n    next.value <- 83:UInt64;\n    if (write)')
    yield tool,'Edit',edits,'72 71 83 72 72 83'
    yield tool,'DirectConst',readonly(direct).replace('ref saved =','const ref saved ='),('34:23',access)
    owner='operand checking failed (code 6)'
    yield tool,'DirectOwner',wrong_owner(direct),('35:23',owner)
    yield tool,'Widen',one(client,read,readonly(read)),('29:5',argument)
    yield tool,'Narrow',one(client,'() -> ref UInt64 in G','() -> ref const UInt64 in G'),('29:5',argument)
    yield tool,'Frozen',one(client,'ref pick =','ref pick:const Pick in g ='),('29:5',access)
    yield tool,'LoseInput',one(client,change,change.replace('ref UInt64 in g','UInt64')),('31:5',action[1])
    yield tool,'LoseResult',one(client,read,read.replace('ref UInt64 in g','UInt64')),('29:5',action[1])
    yield tool,'Escape',one(client,'    return self.current.value',
        '    val temporary <- self.current.value;\n    return temporary'),('12:12','operand checking failed (code 10)')
    wrong=one(client,'    action read','    own region h:Arena <- make region {};\n    action read')
    yield tool,'WrongResultOwner',one(wrong,'-> ref UInt64 in g]','-> ref UInt64 in h]'),('30:5','operand checking failed (code 5)')
    yield tool,'WrongWidth',one(client,read,read.replace('ref UInt64','ref UInt8')),('29:5',action[1])
    yield tool,'ReadOnlySlot',one(client,change,change.replace('ref UInt64','ref const UInt64')),('31:5',action[1])
    yield tool,'Both',client,normal
    for name,source in [('Producer',replacement(migrated(ordinary),'p')),('Calls',replacement(direct)),('Bound',replacement(client))]:
        yield tool,'Override'+name,source,'50 49 49 50 49 50'
    yield tool,'ReadFirst',sequence(client,'preview'),'50 50 49 50 50 50 49 50'
    yield tool,'WriteFirst',sequence(client,'commit'),'50 50 50 49 50 50 50 49'
    yield tool,'PostBuild',one(client,invoke,'    pick.current = next;\n'+invoke),'50 41 49 50 41 50'
    yield tool,'Distinct',one(client,'self.current = self.next',
        'self.current = self.next;\n        self.current.value <- 70:UInt64'),'50 49 70 50 50 70'
    yield tool,'WrittenValue',one(one(client,'(n:UInt64) ->','(val n:UInt64) ->'),'plus:[UInt64','plus:[val UInt64'),normal
    yield tool,'WrittenRef',one(client,'n:UInt64 in G','ref n:UInt64 in G'),normal
    yield tool,'Dead',one(readonly(silent),commit,'    if (false) { action commit = read >>= change };'),('33:34',access)
    yield tool,'OnlyValue',wrong_owner(one(client,commit,'')).replace('commit()','preview()'),'50 49 49 50 49 49'

    yield tool,'Cold',silent,cold
    yield tool,'Swap',swapped(client),normal
    yield tool,'ReverseCold',swapped(silent),cold
    yield tool,'Late',one(client,'49:UInt64;', '59:UInt64;'),'60 59 49 60 60 49'
    yield tool,'Again',one(client,invoke,invoke+invoke),'50 50 49 49 50 50 50 50'
    yield tool,'Abort',cancel(client),cancelled
    preview_only=one(one(client,commit,''),'commit()','preview()')
    yield tool,'Preview',preview_only,'50 49 49 50 49 49'
    yield tool,'FrozenPreview',readonly(preview_only),'50 49 49 50 49 49'
    yield tool,'Commit',one(one(client,preview,''),'preview()','commit()'),'50 50 49 50 50 49'
    yield tool,'BothUnused',readonly(client).replace('exercise(true);',''),('33:21',access)
    for part,edit,site,reason in [('Access',readonly,33,access),('Owner',wrong_owner,34,owner)]:
        for position,target,line in [('After',silent,site),('Before',swapped(silent),site-1)]:
            bad=edit(target)
            yield tool,part+position,bad,(f'{line}:21',reason)
            yield tool,part+position+'Later',bad+bp.later,(f'{line}:21',reason)


def agreement():
    head,provider,relay=bp.spec
    mismatch=('11:18','this method does not satisfy the required knowhow signature')
    for name,files in (
        ('Requirement',(bp.head,provider,relay)),
        ('Method',(head,one(provider,'k:[val const','k:['),relay)),
        ('Field',(head,one(provider,'next:[val const','next:['),relay)),
        ('OtherBinder',(head,one(provider,'next:[val const A','next:[val const B'),relay)),
    ):
        tool=facade(name,'final',files)
        for label,line,col in [('Value',preview,22),('Write',commit,21)]:
            fail=mismatch if name in ('Requirement','Method') else (f'32:{col}','this generic method has no completed body')
            yield tool,label,one(silent,plans,line),fail


if __name__=='__main__':
    verify('ordinary controls and previous limits',controls())
    verify('actions and binds',staged())
    verify('loan contract agreement',agreement())
