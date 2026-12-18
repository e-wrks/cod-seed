"""Fixtures for fixed owners, explicit proof boundaries and the closed delivery."""
from runner import here, library, delivery, leaf, lookup, client, sample, source
from model import compare, pairs

later = 'func later() -> UInt64 { return (2:Int64) }\n'
setup = client.split('    const ref a:')[0]
ordinary = library+leaf+setup+'''    const ref a = leaf(firstHit,left);
    const ref again = a;
    const ref b = leaf(secondHit,left);
    left.atom <- 53:UInt64;
    flag(sameTarget(a,again));
    flag(sameTarget(a,b));
    flag(sameAtom(a,b));
    behave @print(a.atom);
    behave @print(b.atom)
}
'''
direct = '''demo(true,false,true,false);
demo(true,true,true,true);
demo(true,true,true,false);
'''
formal = library+(here/'Formal.inc').read_text()
location = 'operand checking failed (code '
calls = ''.join('demo('+','.join(str(x).lower() for x in row)+');\n' for row in pairs)
counted = leaf.replace('if (hit)', 'behave @print(10:UInt64);\n    if (hit)').replace(
    'const ref fresh','behave @print(20:UInt64);\n    const ref fresh')
deferred = leaf.replace('return fresh','defer { fresh.atom <- 43:UInt64 };\n    return fresh')


def together(src):
    return src.replace('    own region y:Area <- make region {};\n','').replace('Tree in y','Tree in x')


def moved(src,shared):
    extra = '    const ref block = make Growth(1048576:UInt64,7:UInt8) in x;\n'
    if not shared:
        extra += '    const ref extra = make Growth(1048576:UInt64,9:UInt8) in y;\n'
    return src.replace('    left.atom <-',extra+'    left.atom <-')


def region_width(src,bits):
    return src.replace('make region {}',f'make region(128:UInt64 -> capacity_hint,{bits}:UInt64 -> ptr_bits) {{}}')


def words(rows):
    return ' '.join(str(n) for row in rows for n in row)


def predictions(shared,after=41,trace=False,reverse=False):
    for side,hit,other,again in pairs:
        if trace:
            for cached in (hit,again):
                yield [10] if cached else [10,20]
        yield compare(shared,(side!=reverse,hit,other!=reverse,again),after)[0]


def native(body):
    for stage in ('base','trial'):
        yield stage,'Fixed',ordinary+direct,'1 0 1 41 41 1 1 1 53 53 1 0 0 53 41'
        yield stage,'Defer',ordinary.replace(leaf,deferred)+sample,'1 0 1 43 43'
        yield stage,'Prefix',library+leaf+lookup,('26:8','source read failed (code 20)')
        yield stage,'Raw',library+source+sample,('26:8','source read failed (code 20)')
        yield stage,'Allocate',(ordinary+sample).replace('∀[owner O]','∀[const owner O]'),('19:23','const owner cannot supply allocation')
        for name in ('a','again','b'):
            yield stage,'Denied'+name,(ordinary+sample).replace('left.atom <-',name+'.atom <-'),('33:5',location+'7)')
        guard = library+leaf+'''func different(a:const Tree in U,b:const Tree in V) -> bool ∀[const owner U,const owner V] {
    return U is V && sameAtom(a,b)
}
'''+setup+'    flag(different(left,right))\n}\n'+sample
        yield stage,'Refinement',guard,('26:22',location+'5)')
        yield stage,'RepeatedSlot',body.replace('const ref again = a;', 'const ref again = first.a;',1).replace(
            'const ref again = a;', 'const ref again = first.b;')+calls,words(predictions(False))
        yield stage,'Projection',body+sample,('50:9',location+'1)') if stage=='base' else '1 1 0 1 41 41'
        for width in (32,64):
            for chain in (False,True):
                control = formal.replace('ref again = a;', 'ref copy = a; const ref again = copy;') if chain else formal
                yield stage,('Relay' if chain else 'Formal')+str(width),region_width(control,width),'1 0' if stage=='base' else '1 1'
    for width in (32,64):
        alias = formal.replace('    const ref wide','    cache.atom <- 43:UInt64;\n    const ref wide').replace(
            '    flag(sameTarget(a,again))\n','    behave @print(again.atom);\n    flag(sameTarget(a,again))\n')
        yield 'trial','LiveAlias'+str(width),region_width(alias,width),'1 43 1'
    yield 'trial','FormalWrite',formal.replace('    const ref wide','    again.atom <- 43:UInt64;\n    const ref wide'),('20:5',location+'7)')
    for label,binding,code in [('Typed','again:const Tree in x',0),('Cross','again:const Tree in y',6),
                               ('Strengthen','again:Tree in x',7),('Chain','one = a; const ref again',0)]:
        result = ('50:9',location+str(code)+')') if code else words(predictions(False))
        yield 'trial',label,body.replace('ref again = a;',f'ref {binding} = a;',1)+calls,result
    yield 'trial','HiddenWrite',body.replace('left.atom <-','again.atom <-',1)+sample,('52:9',location+'7)')
    yield 'trial','NoAnchor',formal.replace(', ref cache:Tree in O','').replace('check(left,left)','check(left)'),('17:43','allocation through an owner requires')
    bad = library+'''proc dead(ref cached:Tree in O) -> ref const Tree in O ∀[owner O] {
    own region t:Area <- make region {};
    const ref local = make Tree in t { next = null; atom <- 41:UInt64 };
    return local
}
'''+setup+'    const ref tmp = dead(left);\n    behave @print(tmp.atom)\n}\n'+sample
    yield 'trial','Dead',bad,('20:5',location+'5)')
    # Replace only the outer driver for an independent observation of publication.
    prefix = body.split('proc demo')[0]
    failure = '''using "std:exceptions" UnhandledDeferError;
array Words[UInt64]:UInt64
'''
    throwing = counted.replace('    return fresh','''    const ref words = make Words(1:UInt64,0:UInt64);
    defer { behave @print(91:UInt64); words[1:UInt64]:void };
    return fresh''')
    fault = failure+prefix.replace(leaf,throwing)+(here/'Failure.inc').read_text()
    yield 'trial','Cancel',fault,'10 10 20 91 99 53 41'
    yield 'trial','Publish',fault.replace('words[1:','words[0:'),'10 10 20 91 88 53 141'


def valid():
    for shared in (False,True):
        src = together(source) if shared else source
        tag = 'Shared' if shared else 'Split'
        answer = words(predictions(shared))
        yield tag,src,calls,answer
        yield tag+'Count',src.replace(leaf,counted),calls,words(predictions(shared,trace=True))
        yield tag+'Defer',src.replace(leaf,deferred),calls,words(predictions(shared,43))
        yield tag+'Names',src.replace('N1','First').replace('N2','Second').replace('∀[','forall ['),calls,answer
        yield tag+'Reorder',src.replace('within (X,Y)','within (Y,X,Y)'),calls,answer
        swap = src.replace('hit, left)','hit, temp)').replace('hit, right)','hit, left)').replace('hit, temp)','hit, right)')
        yield tag+'Arms',swap,calls,words(predictions(shared,reverse=True))
        for width in (32,64):
            yield tag+'Move'+str(width),moved(src,shared),calls,answer
    yield 'RepeatedProved',together(source).replace('N2','N1'),calls,words(predictions(True))
    yield 'UnguardedProved',together(source).replace('N1 is N2 && ',''),calls,words(predictions(True))
    # Two left deliveries still select different cells on misses.
    fixed = source.replace('hit, right)','hit, left)').replace('(X,Y)','(X)').replace('N2','N1')
    yield 'FixedProved',fixed,calls,words(compare(False,(True,h,True,k))[0] for _,h,_,k in pairs)
    yield 'Literal',source.replace('lookup(firstLeft, firstHit','lookup(true, false').replace(
        'lookup(secondLeft, secondHit','lookup(true, false'),sample,'1 1 0 1 41 41'


def invalid():
    repeated = source.replace('N2','N1')
    yield 'Repeated',repeated,'21:31','cannot prove the second result'
    yield 'RepeatedFlags',repeated.replace('lookup(firstLeft, firstHit','lookup(true, false').replace(
        'lookup(secondLeft, secondHit','lookup(true, false'),'21:31','cannot prove the second result'
    yield 'RepeatedBody',repeated.replace('hit, right)','hit, left)'),'21:31','cannot prove the second result'
    yield 'Unguarded',source.replace('N1 is N2 && ',''),'24:18','sameAtom requires'
    yield 'BadBound',source.replace('(X,Y)','(X)'),'12:22',"leaf's owner is outside"
    yield 'OtherBound',source.replace('(X,Y)','(Y)'),'11:37',"leaf's owner is outside"
    for name in ('a','again','b'):
        yield 'Write'+name,source.replace('left.atom <-',name+'.atom <-'),'22:5','cannot write'
    yield 'Const',source.replace('∀[owner O]','∀[const owner O]'),'3:23','const owner O cannot supply allocation'
    yield 'Unknown',source.replace('N1 is N2','N1 is Other'),'24:24','name disagrees'
