"""Private library roots and complete clients for the fixed-owner comparison."""
from pathlib import Path
import sys
import shutil
from tempfile import mkdtemp

here=Path(__file__).resolve().parent
level=here.parent
root=level.parents[1]
work=Path(sys.argv[1]).resolve()
out=Path(mkdtemp(dir=work,prefix='results-'))
print(out,flush=True)


def load(name):
    return (here/(name+'.cod')).read_text()


def one(s,a,b):
    assert s.count(a)==1,(a,s.count(a))
    return s.replace(a,b)


def migrate(s):
    return s.replace('where [','∀[')


twice=load('Twice')
score=load('Concrete')
native=level/'native-action-bind/native'
head=migrate((native/'Monad.cod').read_text())
body=migrate((level/'generic-action-architecture/native/Ordinary.cod').read_text())
relay=one(migrate((native/'Twice.cod').read_text()),"return x >>= k","return (x >>= k)")
imports='using "monad" (>>=);\nusing "./Ordinary.cod" { Ordinary, Monad };\n'
generic='using "./Relay.cod" twice;\n'
calls='    behave @print(report());\n    behave @print(report())\n'
chain='    action report = twice(x,k,h);\n'
later='func later() -> UInt64 { return (2:Int64) }\n'


def adapt(src):
    return (imports+src.split('\n',1)[1]).replace('[owner G] { saved:', '[owner G] <: Ordinary { saved:').replace(
        'data Inspect[owner G] {','data Inspect[owner G] <: Ordinary {').replace('data Scale {}','data Scale <: Ordinary {}')


def mixed():
    src=adapt(twice)
    return generic+src[:src.index('export proc twice')]+src[src.index('proc exercise'):]


def direct(expr):
    return one(mixed(),generic,'').replace('twice(x,k,h)',expr)


def provider(mode):
    def edit(text):
        return text.replace('[A -> B]',f'[{mode}A -> B]').replace('[B -> C]',f'[{mode}B -> C]')
    return tuple(edit(s) for s in (head,body,relay))


def stage(name,profile,files):
    path=out/name
    exe=path/'bin/cod-booter'
    exe.parent.mkdir(parents=True)
    source=work/profile
    # Hard links keep the private libraries separate without copying a
    # driver for every losing signature variant.
    exe.hardlink_to(source/'build/bin/cod-booter')
    (exe.parent/'clang').symlink_to((source/'build/bin/clang').resolve())
    shutil.copytree(source/'booter/library',path/'lib/cod')
    for lib in (source/'build/lib').glob('*.a'):
        (path/'lib'/lib.name).symlink_to(lib.resolve())
    for file,text in zip(('lib/cod/monad/__modu__.cod','Ordinary.cod','Relay.cod'),files):
        (path/file).write_text(text)
    return exe


def prepare(tool,label,text):
    folder=out/(tool.parents[2].name if tool.parents[1].name=='build' else tool.parents[1].name)/label
    folder.mkdir(parents=True)
    for name in ('Ordinary.cod','Relay.cod'):
        src=tool.parents[1]/name
        if src.exists():shutil.copyfile(src,folder/name)
    path=folder/'Client.cod'
    path.write_text(text)
    return path


def scalar(s,plan):
    s=one(s,'proc exercise()', '''data Number <: Ordinary { n:UInt64 }
const proc Number.(())() -> UInt64 { return self.n }
proc exercise()''')
    return one(s,chain+calls,'''    const ref start = make Number in g { n <- 2:UInt64 };
    action u:[-> UInt64] with Ordinary in g = start;
'''+plan)


def fail(s):
    failure=load('Failure')
    return one(one(one(s,'region Arena',failure[failure.index('using "std:exceptions"'):failure.index('region Arena')]+'region Arena'),
                   '    defer {','    defer {\n        interrupt();'),
               calls, failure[failure.index('    val pending'):failure.index('}\ndemo();')].replace('report(reader)','report()'))


def move(s,width,before):
    s=one(s,'region Arena','array Growth[UInt64]:UInt8\nregion Arena')
    s=one(s,'make region {}',f'make region(128:UInt64 -> capacity_hint,{width}:UInt64 -> ptr_bits) {{}}')
    return one(s,before,'    const ref block = make Growth(1048576:UInt64,7:UInt8) in g;\n'+before)


def mark(s):
    line=next(line for line in s.splitlines() if 'action report =' in line)
    return one(s,'region Arena','proc "C" mark(n:UInt64) -> UInt64;\nregion Arena').replace(
        '    defer {','    mark(10:UInt64):void;\n    defer {\n        mark(11:UInt64):void;').replace(
        '    val tag','    mark(20:UInt64):void;\n    val tag').replace(
        '{ return value *','{ mark(30:UInt64):void; return value *').replace(line,line+'\n    mark(1:UInt64):void;\n')


def controls():
    for name,answer in (('Cell','17 42 17 51'),('Direct','1150 750'),('Reverse','750 1190'),
                        ('Failure','1 10 11 91 41'),('Counter','42 41 42 42')):
        yield name,load(name),answer
    cell=load('Cell')
    cold=cell[:cell.index('    behave')]+'''    behave @print(0:UInt64);
    behave @print(n.value)
}
demo();
'''
    yield 'Unused',cold,'0 42'
    yield 'Omit',one(cold,'    view a := observe(n);\n',''),'0 17'
    inc=one(cell[:cell.index('    n.value <-')].rstrip(';\n')+'\n}\ndemo();\n','42:UInt64','n.value + 1:UInt64')
    yield 'Once',inc,'17 18'
    yield 'Again',one(inc,'    behave @print(a.live.value)','    view b := observe(n);\n    behave @print(b.live.value)'),'17 19'
    counter=load('Counter')
    yield 'Copied',one(counter,'ref a =','val a <-'),'42 41 42 41'
    yield 'After',one(counter,'    return n\n}\nproc byValue','    defer { (n <- 49:UInt64):void }\n    return n\n}\nproc byValue'),'50 49 50 50'
    readonly=one(counter,'ref a =','const ref a =').replace('ref UInt64 in N','ref const UInt64 in N')
    yield 'ReadOnly',one(readonly,'    behave @print(byLoan(a));\n    behave @print(n)\n',''),'42 41'
    yield 'Frozen',readonly,('19:19','operand checking failed')
    yield 'Untaken',one(readonly,'    behave @print(byLoan','    if (false) { behave @print(byLoan').replace(
        'byLoan(a));','byLoan(a)) };'),('19:32','operand checking failed')
    yield 'Projection',load('Observation'),{'--run':('6:32','lexical record is outside')}
    reverse=load('Reverse')
    yield 'Stored',one(reverse,'    spare.past','    spare.tag <- 110:UInt64;\n    spare.past'),'750 1290'


hold='''    view a := x();
    view b := x();
    spare.past <- 9:UInt64;
    behave @print(h(k(b)));
    behave @print(h(k(a)))
'''
twocalls='    view b := x();'
retained=one(mixed(),chain+calls,hold)
before='    const ref inspector = make Inspect in g { spare = spare };'
second='''    own region e:Arena <- make region {};
    const ref other = make Tree in e { past <- 3:UInt64 };
    const ref inspector = make Inspect in e { spare = other };'''
suffix='    behave @print(1:UInt64)\n'
cold=one(mixed(),calls,suffix)
writes=one(cold,'    val tag','    item.root.past <- 8:UInt64;\n    val tag')
readonly=one(cold,'ref reader =','ref reader:const Reader in g =')
retire=one(retained,'proc exercise()', '''proc target(view item:const Hit[G]) -> ref const Tree in G ∀[const owner G] {
    return item.root
}
proc exercise()''').replace(hold,'''    view a := x();
    const ref got = target(a);
    spare.past <- 9:UInt64;
    behave @print(got.past)
''')
escape=retire.replace('ref const Tree in G','ref const UInt64 in G').replace('return item.root','return item.saved').replace('got.past','got')
naked=direct('x >>= k')
mode='val const '
spec=provider(mode)

# Preserve the draft action clauses at the call site. Only the generic
# declaration uses the staged unkinded binders and the two private markers.
encoded=adapt(twice).replace('∃[arg P, A -> P] action k:[P','action k:[val const A').replace(
    '∃[arg Q, B -> Q] action h:[Q','action h:[val const B')
local=one(encoded,'cap M, view A, view B, view C','M, A, B, C')
concrete=one(adapt(score),'cap M','M')
survive=retire.replace('return item.root','return lend(item.root)').replace('proc target',
    'proc lend(t:const Tree in G) -> ref const Tree in G ∀[const owner G] { return t }\nproc target')
linked=retire.replace('data Tree { past:', 'data Tree { ptr next:Tree, past:').replace(
    'make Tree in g { past','make Tree in g { next = null; past')
number='    action numeric = twice(u,h,h);\n    behave @print(numeric());\n'
old=one(naked,calls,'    action scaled = report >>= h;\n'+calls.replace('report()','scaled()'))
identity=one(mixed(),'spare = spare','spare = original')
equal=one(mixed(),'past <- 8:UInt64','past <- 2:UInt64')
entry='''data Plus <: Ordinary {}
const proc Plus.(())(val value:UInt64) -> UInt64 { return value + 1:UInt64 }
'''
def distinct(reverse=False,explicit=True):
    declarations='''    const ref plus = make Plus in g {};
    action j:[val UInt64 -> UInt64] with Ordinary in g = plus;
'''
    extra='    action sum = twice(u,h,j);\n'
    scale=chain.replace('x,k,h','u,h,h')
    text=scalar(mixed(),declarations+(extra+scale if reverse else scale+extra)+'''    behave @print(report());
    behave @print(sum());
    behave @print(report())
''')
    text=one(text,'proc exercise()',entry+'proc exercise()')
    if explicit:
        return text
    return one(one(text,'val UInt64','UInt64'),'(val value:','(value:')


def altered(src,change):
    """Keep the receiver binding correct. The enclosing call must reject."""
    if change=='other':
        return one(src,'data Reader','view Other[owner N] { val saved:UInt64, const ref root:const Tree in N, }\ndata Reader').replace(
            'item:const Hit[','item:const Other[').replace('view const Hit[g]','view const Other[g]')
    if change=='split':
        return one(one(src,before,second),'[view const Hit[g] -> UInt64] with Ordinary in g',
                   '[view const Hit[e] -> UInt64] with Ordinary in e')
    if change=='mutable':
        return src.replace('item:const Hit[','item:Hit[').replace('view const Hit[g]','view Hit[g]')
    if change=='scalar':
        return src.replace('value:UInt64','value:Int64').replace(
            'value * 10:UInt64','(value:UInt64) * 10:UInt64').replace('h:[UInt64','h:[Int64')
    raise ValueError(change)


def together(first=True):
    # One module, one choice of implementation and two fresh exercise frames.
    shared=concrete[concrete.index('proc scoreAndScale'):concrete.index('proc exercise')]
    second=concrete[concrete.index('proc exercise'):].split('\nexercise();')[0].replace('exercise','again')
    return local[:local.index('proc exercise')]+shared+local[local.index('proc exercise'):].split(
        '\nexercise();')[0]+'\n'+second+'\n'+('exercise();\nagain();\n' if first else 'again();\nexercise();\n')


def numeric_only():
    return scalar(mixed(),chain.replace('twice(x,k,h)','u >>= h')+calls)
