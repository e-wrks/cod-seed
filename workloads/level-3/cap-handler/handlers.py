"""Build the named-tag comparisons from the two pinned programs."""
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'cap-invocation'))
from orders import v, one, stops

earlier=(here/'Earlier.cod').read_text()
draft=(here/'Attempt.cod').read_text()
handler='here symbol @reject() -> ⊥;'
inner='    effect @reject = () => { return tag };\n'
outer='    effect @reject = () => { return 99:UInt64 };\n'
trigger='    if (self.miss) { behave @reject() }\n'
last='    return run(saved) + 1:UInt64'
seven='    return 7:UInt64'
test='    action test:'
tag='    val tag <- self.tag;'
attempt='proc (const Attempt in G).(())() -> UInt64'
basic=[41,1,43,99]
blank=[1,1,1,1]
no_handler='no installed here symbol'
outside='the receiver requires a symbol outside the declared cap'


def site(src,fragment):
    assert src.count(fragment)==1,fragment
    pos=src.index(fragment)
    return f"{src.count(chr(10),0,pos)+1}:{pos-src.rfind(chr(10),0,pos)}"


def without(src):
    return one(src,outer,'')


def idle(src):
    # Keep all constructions and any installations before the first print.
    body=src[:src.index('    behave @print(')]
    return body+seven+src[src.index('\n}',src.index('proc demo')):]


def expire(src,which=outer):
    return one(src,which,'    {{\n    '+which+'    }};\n')


def ambient(src):
    return one(without(src),test,outer+test)


def reader(src):
    if 'cap Reader' in src:
        return one(src,'with Ordinary in g','with Reader in g')
    src=one(src,attempt,attempt+' from (@reject)')
    return one(src,'test:[-> UInt64] in g','test:[-> UInt64] from (@reject) in g')


def trace(src,declared=True):
    src=one(src,'    return p()','    defer { behave @print(10:UInt64) };\n    return p()')
    src=one(src,tag,'    defer { behave @print(20:UInt64) };\n'+tag)
    if not declared:
        return src
    if 'cap Reader' in src:
        return one(src,'cap Ordinary;','cap Traced with (@print);').replace('with Ordinary in g','with Traced in g')
    src=one(src,attempt,attempt+' from (@print)')
    return one(src,'test:[-> UInt64] in g','test:[-> UInt64] from (@print) in g')


def normal(src):
    return one(src,trigger,'')


def fixed(src):
    # One concrete Reader helper for the probe, direct invocation of test.
    src=one(src,'with M in G','with Reader in G')
    return one(src,'cap M, ','').replace('run(test)','test()')


def forwarded_cleanup(src):
    return one(trace(src),inner,'').replace('(@print)','(@print,@reject)')


def variants(src):
    yield 'Full',src
    yield 'Zero',src.replace(' + 1:UInt64','')
    yield 'Normal',normal(src)
    yield 'Seven',one(without(src),last,seven)
    yield 'Cold',idle(without(src))
    yield 'Absent',without(src)
    yield 'AbsentZero',without(normal(src))
    yield 'Expired',expire(src)
    yield 'ExpiredZero',expire(normal(src))
    yield 'Open',one(src,inner,'')
    yield 'Unproved',idle(one(ambient(src),inner,''))
    yield 'Lost',idle(expire(ambient(src),inner))
    yield 'Reader',reader(one(src,inner,''))
    yield 'ReaderNormal',reader(one(normal(src),inner,''))
    yield 'ReaderMissing',one(without(reader(src)),last,seven)
    yield 'ReaderCold',idle(without(reader(one(src,inner,''))))
    yield 'Trace',trace(src)
    yield 'TraceBare',trace(src,False)
    yield 'TraceZero',normal(trace(src))
    yield 'TraceOut',forwarded_cleanup(src)
    yield 'TraceReturning',one(trace(src),inner,inner.replace('return tag','return tag + 4:UInt64'))

stamp='    effect @stamp <- 10:UInt64;\n'
intercept_handler='    effect @reject = () => { return 77:UInt64 };\n'
stamp_declaration='val symbol @stamp:UInt64;'
inner_stamp='    effect @stamp <- 30:UInt64;\n'


def supplier(src):
    # Expire the installation at the end of an admitted supplying
    # activation. The following run must find its own live handler.
    parameter='from (@reject)' if 'cap Reader' not in src else 'with Reader'
    clause='where ' if 'cap Reader' not in src else '∀'
    body=f'''proc intercept(action x:[-> UInt64] {parameter} in G) -> UInt64 {clause}[const owner G] {{
{intercept_handler}    return run(x) + 2:UInt64
}}
'''
    return one(one(src,'proc demo',body+'proc demo'),last,'    behave @print(intercept(saved));\n'+last)


def marked(src,public=True,installed=True,covered=False):
    src=one(src,handler,handler+'\n'+stamp_declaration)
    src=one(trace(src),'behave @print(10:UInt64)','behave @print(@stamp)')
    if public:
        src=src.replace('(@print)','(@print,@stamp)')
    if covered:
        src=one(src,tag,inner_stamp+tag)
    if installed:
        src=one(src,test,stamp+test)
    return src


def sequence(src,flags):
    begin=src.index('    behave @print(')
    call=src[begin:src.index('    r.miss <-',begin)]
    rows=[]
    for i,miss in enumerate(flags):
        rows.append(f'    a.tag <- {51+i}:UInt64;\n    r.miss <- {str(miss).lower()};\n'+call)
    return src[:begin]+''.join(rows)+src[src.index(last):]


def other(src):
    return one(one(src,handler,handler+'\nhere symbol @skip() -> ⊥;'),outer,outer.replace('@reject','@skip'))


def scalar(src):
    # The value can be read in the handler. It cannot supply the handler.
    src=one(src,handler,handler+'\n'+stamp_declaration)
    return one(src,test,stamp+test)


def additions(src):
    yield 'Intercept',supplier(src)
    yield 'InterceptNo',supplier(without(src))
    yield 'InterceptZero',normal(supplier(src))
    yield 'InterceptZeroNo',normal(supplier(without(src)))
    yield 'InterceptTrace',trace(supplier(src))
    yield 'OtherHere',other(src)
    yield 'ValueOnly',scalar(without(src))
    yield 'WrongOperator',one(src,outer,'    effect @reject <- 44:UInt64;\n')
    yield 'WrongRead',one(src,last,'    return @reject')
    yield 'Immediate',marked(src)
    yield 'ImmediateLost',marked(src,installed=False)
    yield 'ImmediateInside',marked(src,public=False,covered=True)
    yield 'ImmediateOmitted',marked(src,public=False)
    yield 'ImmediateDormant',idle(marked(src,public=False))
    yield 'ImmediateCold',idle(marked(src,installed=False))
    yield 'ImmediateExpired',expire(marked(src),stamp)
    yield 'ImmediateMissingHere',without(marked(src))
    yield 'ImmediateOnly',one(without(marked(src)),last,seven)


def mixed(src):
    # The same Reader contract exposes a scalar and a synchronous exit.
    src=one(src,handler,handler+'\n'+stamp_declaration)
    src=src.replace('(@reject)','(@reject,@stamp)')
    src=one(src,'return 0:UInt64','return @stamp')
    return one(one(src,tag,inner_stamp+tag),outer,stamp+outer)


def cleanup_proc(src):
    text=one(src,handler,handler+'''
proc symbol @mark() -> UInt64;
proc @mark() -> UInt64 { return 10:UInt64 }''')
    text=one(trace(text),'behave @print(10:UInt64)','behave @print(behave @mark())')
    return one(text.replace('(@print)','(@print,@mark)'),test,'    effect proc @mark;\n'+test)


def symbol_kinds(src):
    combined=mixed(src)
    yield 'Mixed',combined
    yield 'MixedNormal',normal(combined)
    yield 'MixedNoExit',without(combined)
    yield 'MixedNoValue',one(combined,stamp,'')
    yield 'MixedNoInside',idle(one(combined,inner_stamp,''))
    yield 'MixedFree',one(normal(combined),'return @stamp','return 0:UInt64')
    yield 'MixedFreeAbsent',one(one(normal(combined),'return @stamp','return 0:UInt64'),stamp,'')
    yield 'MissingInnerNormal',idle(one(normal(ambient(src)),inner,''))
    yield 'SeparateValue',one(scalar(src),'return 99:UInt64','return @stamp')


def repeated(src):
    # Four activations of Attempt per demo. The last Probe sees the
    # fourth miss flag and must use the restored installation if needed.
    from itertools import product
    for flags in product((False,True),repeat=4):
        text=sequence(src,flags)
        label=''.join(str(int(f)) for f in flags)
        answers=[51+i if miss else 1 for i,miss in enumerate(flags)]
        yield 'Attempt'+label,text,answers+[99 if flags[-1] else 1]
        first=flags.index(True) if any(flags) else 4
        yield 'Bypass'+label,reader(one(text,inner,'')),[1]*first+([99] if first<4 else [1])
    text=one(src,'proc demo()','proc demo(fallback:UInt64)')
    text=one(text,'return 99:UInt64','return fallback')
    calls='\n'.join(f'behave @print(demo({n}:UInt64));' for n in (81,82,83))
    yield 'Destinations',one(text,'behave @print(demo());',calls),[41,1,43,81,41,1,43,82,41,1,43,83]


def trace_values(answers,generic,inside=10):
    log=[]
    for value in answers[:-1]:
        log.extend([inside,20])
        if generic:
            log.append(10)
        log.append(value)
    return log+[10,answers[-1]]


def rejects(text):
    return site(text,'demo());'),no_handler


def missing(text):
    return site(text,'demo());'),v.need


def bad_cap(text,installed):
    if installed:
        return site(text,attempt),v.need
    return site(text,'action test:'),outside


def uses(src,installed):
    marked_values=trace_values(basic,not installed)
    values={
        'Full':basic,'Zero':[41,0,43,99],'Normal':blank,'Seven':[41,1,43,7],'Cold':[7],
        'Reader':[99],'ReaderNormal':blank,'ReaderCold':[7],
        'TraceOut':[10,20,99] if installed else [10,20,10,99],
        'TraceReturning':trace_values([45,1,47,99],not installed),
        'Trace':marked_values,'TraceZero':trace_values(blank,not installed),'TraceBare':marked_values,
        'Intercept':[41,1,43,77,99],'InterceptZero':[1,1,1,2,1],
        'InterceptTrace':marked_values[:-2]+[10,77,10,99],
        'Immediate':marked_values,'ImmediateInside':trace_values(basic,not installed,30),
        'ImmediateCold':[7],'ImmediateOnly':marked_values[:-2]+[7],
        'Mixed':[41,31,43,99],'MixedNormal':[31,31,31,11],'MixedFree':blank,
        'SeparateValue':[41,1,43,10],
    }
    for name,text in [*variants(src),*additions(src),*symbol_kinds(src)]:
        if name in values:
            want=values[name]
        elif name in ('Absent','AbsentZero','ReaderMissing','InterceptNo','InterceptZeroNo',
                      'OtherHere','ValueOnly','ImmediateMissingHere','MixedNoExit'):
            want=rejects(text)
        elif name in ('ImmediateLost','ImmediateExpired','MixedNoValue','MixedFreeAbsent'):
            want=missing(text)
        elif name in ('Open','Unproved','ImmediateOmitted','ImmediateDormant','MixedNoInside','MissingInnerNormal'):
            want=bad_cap(text,installed)
        elif name in ('Expired','ExpiredZero','Lost'):
            point=site(text,'effect @reject = () => { return '+('tag' if name=='Lost' else '99'))
            want=(point,'effect operator does not match the declared symbol')
        elif name=='WrongRead':
            want=(site(text,'@reject\n}'),'a here symbol requires an inline installation')
        elif name=='WrongOperator':
            want=(site(text,'44:UInt64'),'owning native construction requires fresh acquisition')
        else:
            raise ValueError(name)
        yield name,text,want
    yield from repeated(src)


def dual(src):
    # Concrete helpers retain the exact two public contracts.
    text=one(src,'with M in G','with Reader in G')
    text=one(text,'cap M, ','').replace('run(test)','attempt(test)')
    helper='''proc attempt(action p:[-> UInt64] with Ordinary in G) -> UInt64 ∀[const owner G] {
    return p()
}
'''
    return one(text,'proc demo',helper+'proc demo')


def imported(src):
    folder=v.out
    for home in ('One','Two'):
        (folder/(home+'.cod')).write_text('export '+handler+'\n')
    for home in ('One','Two'):
        for mode in ('using symbol','symbol from'):
            imports='using symbol "./../../One.cod" @reject;\n'+mode+' "./../../'+home+'.cod" @reject as @again;'
            body=one(src,handler,imports)
            extra=mode.split()[0]+home
            yield extra+'Outer',one(body,outer,outer.replace('@reject','@again'))
            yield extra+'Inner',one(body,inner,inner.replace('@reject','@again'))
