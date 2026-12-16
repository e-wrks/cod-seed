"""Native expressions. The compiler reads every operation, binding and provider."""
from pathlib import Path
import shutil
import subprocess as sp
import sys
from tempfile import TemporaryDirectory
here = Path('workloads/level-3/generic-action-architecture').resolve()
prior = here.parent/'native-action-bind'
contract = here.parent/'action-contracts/native'
tool = Path(sys.argv[1]).resolve()
wanted = set(sys.argv[2:]) or {side + test for side in ('FirstSide','LastSide') for test in
    ('Formal','OppositeFormal','Result','OppositeResult','InvokeLocal','InvokeField','InvokeProc','Operation','Written','Refused','Later','LaterReverse','Unused','Reexport','TwoConflicts','ReverseConflicts','Both','One','Other','Local','OppositeLocal','Field','Proc','OppositeField','OppositeProc','Conflict','SelectedReverse')}
seen, failed = set(), []
wrong = 'code 2)'
limit = 'outside the supported compiler profile'
missing = 'no selected knowhow implementation'
supply = 'symbol supply is unproved'


def case(label, source, value='41', error='', move=False):
    if wanted and label not in wanted:
        return
    seen.add(label)
    name = label+'.cod'
    (w/name).write_text(source)
    for mode in ['--check-declarations','--emit-c-provider','--run']:
        p = sp.run([compiler,mode,name]+(['.'] if mode=='--emit-c-provider' else []),
                   cwd=w,text=True,capture_output=True)
        if error:
            ok = p.returncode in (1,2,6,8) and error in p.stderr
        else:
            ok = p.returncode==0 and p.stdout.split()==(value.split() if mode=='--run' else [])
        if not ok:
            print('unexpected',label,mode,p.returncode,p.stdout[:160],p.stderr[:280],flush=True)
            failed.append(label)
            return
    if move:
        sp.run([compiler,name,'client.o'],cwd=w,check=True)
        sp.run([compiler.with_name('clang'),'client.o','-Wl,--wrap=mremap',
                here.parent/'fixity-expressions/observe_move.c',w/'lib/libcod-runtime.a','-o','observe'],
               cwd=w,check=True)
        p = sp.run([w/'observe'],cwd=w,text=True,capture_output=True,check=True)
        half = value.split()[:len(value.split())//2]
        assert p.stdout.split()==(['result','region','moved']+half)*2, p.stdout
    print(label,error or value,flush=True)


def old(name):
    return (prior/'native'/(name+'.cod')).read_text()


def read(name):
    return (here/'native'/(name+'.cod')).read_text()


def cases():
    shutil.copy(here/"native/Decide.cod",w)
    shutil.copy(here/'native/Base.cod',w)
    provider = 'import "monad" Alternative\nusing "./Base.cod" Family\n'+read('Ends').replace('Parsing','Family')
    for side,slot in [('FirstSide','left'),('LastSide','right')]:
        (w/(side+'.cod')).write_text(provider.replace('self.left()', 'self.'+slot+'()'))
        (w/('Use'+side+'.cod')).write_text(read('Use').replace('FirstSide',side))
    for i in range(2):
        order = ['FirstSide','LastSide'][::1-2*i]
        main = ''.join(f'using "./Use{n}.cod" observe{n}\n' for n in order)
        main += 'using symbol "std:io" @print;\n'
        main += ''.join(f'behave @print(observe{n}());\n' for n in order+[order[0]])
        case('Worlds'+str(i),main,['17 31 17','31 17 31'][i])
        conflict = read('Use').replace('using "./FirstSide.cod" Alternative',
            '\n'.join(f'using "./{name}.cod" Alternative' for name in order))
        case('Conflict'+str(i),conflict,error='multiple selected knowhow')
        case('Idle'+str(i),conflict.split('    action chosen')[0]+'    return left()\n}\n',error='multiple selected knowhow')
    for i in range(2):
        order = ['FirstSide','LastSide'][::1-2*i]
        def reverse(source):
            if i:
                return source.replace('FirstSide','Swap').replace('LastSide','FirstSide').replace('Swap','LastSide')
            return source
        provider=reverse(read('Hide'))
        client=reverse(read('Cross'))
        given=['17','31'][i]
        later=['43','31'][i]
        # Same family on both sides. Invocation is fixed. The subsequent
        # independent choice uses the caller's locally selected operation.
        (w/'Hide.cod').write_text(provider)
        client=client.replace('    return before()', '''    const ref c = make UInt64 in g { 43:UInt64 };
    action new_leaf = source(c,false);
    action outer = prefer(keep(before),new_leaf);
    behave @print(before());
    behave @print(outer());
    return before()''')
        client='using symbol "std:io" @print;\n'+client.replace('using symbol "std:io" @print;','')
        case('FamilyOnly'+str(i),client,' '.join([given,later,given]))
        case('FamilyReverse'+str(i),client.replace('keep(before),new_leaf','new_leaf,keep(before)'),
             ' '.join([given,given if not i else '43',given]))
        explicit=provider.replace('with Family','with Alternative[Family]')
        (w/'Hide.cod').write_text(explicit)
        same=reverse(read('Cross').replace('LastSide.cod','FirstSide.cod'))
        slot='with Alternative[Family] in G }'
        case('Retained'+str(i),same.replace('with Family in G }',slot),given)
        other=reverse(read('Cross'))
        case('CompetingSlot'+str(i),other.replace('with Family in G }',slot),error=wrong)
        direct=other.split('    const ref slot')[0]+'    action prior = keep(chosen);\n    return prior()\n}'+other.split('    return before()\n}')[1]
        case('InvokeOnly'+str(i),direct,given)
        case('Clash'+str(i),direct.replace('return prior()','action outer = prefer(prior,right); return outer()'),error=wrong)
        case('ReversedClash'+str(i),direct.replace('return prior()','action outer = prefer(right,prior); return outer()'),error=wrong)
        empty = direct.replace('using "./'+order[1]+'.cod" Alternative\n','')
        case('OnlyInvocation'+str(i),empty,given)
        case('ProofRelay'+str(i),empty.replace('return prior()', 'action pair = prefer(prior,prior); return pair()'),given)
        case('NoBare'+str(i),empty.replace('return prior()','action pair = prior <|> prior; return pair()'),error='name binding failed')
        annotated = direct.replace('action prior = keep(chosen);',
            'action prior:[-> UInt64] with Alternative[Family] in g = keep(chosen);')
        case('LocalProofClash'+str(i),annotated,error=wrong)
        fixed=other.replace('with Family in G }',slot)
        idle=fixed.split('    action before')[0]+'    return 41:UInt64\n}'+fixed.split('    return before()\n}')[1]
        case('IdleSlot'+str(i),idle,error=wrong)
        case('RebindClash'+str(i),fixed.replace('rule = chosen','rule = right').replace('slot.rule = right','slot.rule = chosen'),error=wrong)
        case('PreparedSlot'+str(i),fixed.replace('rule = chosen','rule = keep(chosen)'),error=wrong)
        case('MissingProof'+str(i),explicit.replace('using "./'+order[0]+'.cod" Alternative','using "monad" Alternative'),error=missing)

    # Both producers forward the same Base.source receiver. Only the
    # published proof varies. No local Alternative is needed for these inputs.
    for name, target, expected, rival in [
        ('FirstSide', 'LastSide', '17', '43'),
        ('LastSide', 'FirstSide', '43', '17'),
    ]:
        leaf = read('Hide').replace('FirstSide',name).replace(
            'with Family', 'with Alternative[Family]').replace(
            'prefer(keep(left),keep(right))', 'keep(left)')
        (w/'Selected.cod').write_text(leaf)
        source = f'''using "./Selected.cod" choose{name} as fetch
using "./Base.cod" {{ Family, source }}
using "./Decide.cod" prefer
using "./Identity.cod" keep
using symbol "std:io" @print
region Grammar {{}}
proc observe() -> UInt64 {{
    own region g:Grammar <- make region {{}};
    const ref a = make UInt64 in g {{ 17:UInt64 }};
    const ref c = make UInt64 in g {{ 43:UInt64 }};
    action old = keep(keep(fetch(a,c)));
    action raw = source(c,true);
    action second = fetch(c,a);
    assert old() == 17:UInt64;
    action result = prefer(old,raw);
    return result()
}}
behave @print(observe());
'''
        # These expectations record observations, including the new boundary rules.
        case(name+'Later',source.replace('prefer(old,raw)','prefer(keep(prefer(old,raw)),raw)'),expected)
        case(name+'LaterReverse',source.replace('prefer(old,raw)','prefer(raw,keep(prefer(raw,old)))'),rival)
        (w/'Facade.cod').write_text('using "./Selected.cod" choose'+name+' as pickup; export pickup;\n')
        case(name+'Reexport',source.replace('Selected.cod" choose'+name,'Facade.cod" pickup'),expected)
        (w/'Other.cod').write_text(leaf.replace(name,target))
        conflict='using "./Other.cod" choose'+target+' as other;\n'+source.replace('fetch(c,a)','other(c,a)')
        for order,expr in [('TwoConflicts','prefer(old,second)'),('ReverseConflicts','prefer(second,old)')]:
            case(name+order,conflict.replace('prefer(old,raw)',expr),error=wrong)
        annotated='using "./'+target+'.cod" Alternative;\n'+source.replace('action result = prefer(old,raw);','action result:[-> UInt64] with Alternative[Family] in g = old;').replace('return result()','return 41:UInt64')
        case(name+'Unused',annotated,error=wrong)
        case(name+'Both',source.replace('prefer(old,raw)','prefer(old,second)'),expected)
        case(name+'One',source,expected)
        case(name+'Other',source.replace('prefer(old,raw)','prefer(raw,old)'),rival)
        opp='using "./'+target+'.cod" Alternative\n'
        local=source.replace('    action result', '    action seen:[-> UInt64] with Family in g = old;\n    action result').replace('prefer(old,raw)','prefer(seen,raw)')
        field=local.replace('region Grammar', 'data Slot[owner G] { action rule:[-> UInt64] with Family in G }\nregion Grammar').replace(
            'action seen:[-> UInt64] with Family in g = old;',
            'const ref store = make Slot in g { rule = old };\n    action seen = store.rule;')
        passed=local.replace('region Grammar', 'proc pass(action x:[-> UInt64] with Family in G) -> action[-> UInt64] with Family in G where [const owner G] { return x }\nregion Grammar').replace(
            'action seen:[-> UInt64] with Family in g = old;', 'action seen = pass(old);')
        case(name+'Local',local,error=missing)
        case(name+'OppositeLocal',opp+local,rival)
        for route,text in [('Field',field),('Proc',passed)]:
            case(name+route,text,error=missing)
            case(name+'Opposite'+route,opp+text,rival)
        case(name+'Conflict',opp+field.replace('with Family in G }','with Alternative[Family] in G }'),error=wrong)
        case(name+'SelectedReverse','using "./'+name+'.cod" Alternative\n'+source.replace('prefer(old,raw)','prefer(raw,old)'),rival)


        formal='''proc pass(ref anchor:UInt64 in G, action x:[-> UInt64] with Family in G, action y:[-> UInt64] with Family in G)
    -> UInt64 where [owner G] {
    action result = prefer(x,y);
    return result()
}
'''
        called = source.replace('region Grammar',formal+'region Grammar').replace(
            'action result = prefer(old,raw);\n    return result()', 'return pass(a,old,raw)')
        case(name+'Formal',called,error=missing)
        case(name+'OppositeFormal',opp+called,rival)
        (w/'Weak.cod').write_text('using "./Selected.cod" choose'+name+' as selected;\nusing "./Base.cod" Family;\n'+
            'export proc erase(ref a:UInt64 in G, ref b:UInt64 in G) -> action[-> UInt64] with Family in G where [owner G] { return selected(a,b) }\n')
        weaken='using "./Weak.cod" erase;\n'+source.replace('fetch(a,c)','erase(a,c)')
        case(name+'Result',weaken,error=missing)
        case(name+'OppositeResult',opp+weaken,rival)
        for route,text in [('Local',local),('Field',field),('Proc',passed)]:
            case(name+'Invoke'+route,text.replace('action result = prefer(seen,raw);\n    return result()', 'return seen()'),'17')
        bare='using "monad" (<|>);\n'+source.replace('prefer(old,raw)','raw <|> old')
        case(name+'Operation',bare,rival)
        trace='''proc mark(action x:[-> UInt64] with Family in G, n:UInt64) -> action[-> UInt64] with Family in G where [const owner G] {
    behave @print(n);
    return x
}
'''
        traced=source.replace('region Grammar',trace+'region Grammar').replace('prefer(old,raw)','prefer(mark(raw,10:UInt64),fetch(a,c))')
        (w/'Selected.cod').write_text('using symbol "std:io" @print;\n'+leaf.replace('    action left','    behave @print(a);\n    action left'))
        case(name+'Written',traced,'17 43 10 17 '+rival)
        refused=traced.replace('    return x','    const ref values = make Words(1:UInt64,2:UInt64);\n    behave @print(values[n]);\n    return x').replace(
            'proc mark','using "std:exceptions" IndexOutOfBoundsError;\narray Words[UInt64]:UInt64\nproc mark').replace(
            '    action result = prefer(mark','    try { action result = prefer(mark').replace(
            'return result()', 'return result() } catch (f:const IndexOutOfBoundsError) { return 71:UInt64 }')
        case(name+'Refused',refused,'17 43 10 71')

with TemporaryDirectory() as tmp:
    w=Path(tmp)/'client'
    sp.run(['bash',prior/'prefix.sh',tool,w],check=True)
    compiler=w/'bin/cod-booter'
    (w/'lib/cod/monad/__modu__.cod').write_text(old('Monad'))
    for name in ["Identity"]:
        shutil.copy(prior/'native'/(name+'.cod'),w)
    shutil.copy(contract/'PolicyTypes.cod',w)
    (w/'Counted.cod').write_text((contract/'Counted.cod').read_text()+'export type Empty;\n')
    cases()
    print(len(seen)-len(failed),'programs in three modes')
    if failed or wanted-seen:
        sys.exit(str(failed)+' '+str(wanted-seen))
