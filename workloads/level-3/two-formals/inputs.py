"""Keep hits, final state and the policy observation separate."""
from pathlib import Path
import sys

from close import draft, specialize, Rejected

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent/'bind-cap'))
from callers import bp, one, use, loans
from verify import verify, argument, access, generic, reading
from observe import link

concrete = (here/'Concrete.cod').read_text()
assert specialize(draft)[0] == concrete
ordinary = (here/'Decision.cod').read_text()
installed_edit = one(concrete, 'ref saved = x()', 'ref saved = x();')
live = '50 50 49 1 50 49 49 0'
early = '50 49 49 1 50 50 49 0'
twice = '50 49 49 0 50 50 49 1'
redirect = '50 49 50 1 50 49 49 0'
values = '50 49 49 1 50 49 49 0'
cancelled = '91 41 49 49 1 91 41 49 49 0'

operands = 'read,plus,change,pick.post'
line = '    behave @print(decide(' + operands + '));'
swapped = one(draft,operands,'read,change,plus,pick.post')
readonly = draft.replace('-> ref UInt64','-> ref const UInt64')
both = one(readonly,operands,'read,plus,plus,pick.post')
extra = '    const ref other = make Pick in g { current = old; next = next; post <- write };\n'


def abort(src):
    failure = bp.load('Failure')
    src = one(src,'region Arena',failure[failure.index('using "std:exceptions"'):failure.index('region Arena')]+'region Arena')
    src = one(src,'!self.post):void','!self.post):void;\n        interrupt()')
    return one(src,line,'''    val pending <- 41:UInt64;
    try {
        (pending <- decide(read,plus,change,pick.post)):void
    } catch (bad:const UnhandledDeferError) { behave @print(91:UInt64) };
    behave @print(pending);''')


def cases():
    yield 'Live',draft,live,[30,20]
    yield 'Copied',one(draft,'write:const bool in G','write:bool'),early,[20,30]
    snap = one(draft,'    view saved:', '    val earlier <- write;\n    view saved:')
    yield 'Snapshot',one(snap,'if (write)','if (earlier)'),early,[20,30]
    yield 'Independent',one(draft,line,extra+line.replace('pick.post','other.post')),early,[20,30]
    yield 'Twice',one(draft,'    if (write)','    ref duplicate = x();\n    if (write)'),twice,[20,30]
    yield 'LastTarget',one(draft,
        '!self.post):void','!self.post):void;\n        return self.current.value'),redirect,[30,20]
    yield 'Same',one(draft,'next = next','next = old'),live,[30,20]
    yield 'Exchange',swapped,early,[20,30]
    yield 'Readonly',both,values,[20,20]
    yield 'Cancel',abort(draft),cancelled,[None,None]


def trace(src):
    src = one(src,'region Arena','proc "C" mark(n:UInt64) -> UInt64;\nregion Arena')
    src = one(src,'    defer {','    mark(10:UInt64):void;\n    defer {\n        mark(11:UInt64):void;')
    src = one(src,'{ return n +','{ mark(20:UInt64):void; return n +')
    src = one(src,'    n <-','    mark(30:UInt64):void;\n    n <-')
    return one(src,' = bump;', ' = bump;\n    mark(1:UInt64):void;')


def ordinary_cases():
    yield 'Late',ordinary,live
    yield 'Copied',one(ordinary,'write:const bool in G','write:bool'),early
    snap = one(ordinary,'    ref saved =','    val earlier <- write;\n    ref saved =')
    yield 'Snapshot',one(snap,'if (write)','if (earlier)'),early
    test = '    behave @print(decide(pick,pick.post));'
    yield 'Independent',one(ordinary,test,extra+test.replace('pick.post','other.post')),early
    yield 'Twice',one(ordinary,'    if (write)','    ref duplicate = produce(p);\n    if (write)'),twice
    yield 'Redirect',one(ordinary,'increment(saved)','increment(p.current.value)'),redirect
    yield 'Same',one(ordinary,'next = next','next = old'),live
    ro = one(ordinary,'-> ref UInt64','-> ref const UInt64')
    ro = one(ro,'ref saved =','const ref saved =').replace('exercise(false);\n','')
    yield 'Readonly',ro,('20:25',access)
    yield 'Untaken',one(ro,'exercise(true);','behave @print(7:UInt64);'),('20:25',access)
    yield 'TwoValues',one(ro,'increment(saved) where [G]','plus(saved)'),'50 49 49 0'
    yield 'Copy',one(ordinary,'ref saved =','val saved <-'),('20:25','operand checking failed (code 5)')


def installed():
    for tool in (bp.root/'build/bin/cod-booter',bp.root/'build/checked/bin/cod-booter'):
        for label,src,answer in ordinary_cases():
            yield tool,label,src,answer
        for name,src in [('Issue',concrete),('Semicolon',installed_edit),('Literal',draft)]:
            yield tool,name,src,('6:44',reading)
        initial = installed_edit.replace('using "monad" Ordinary\n','').replace(' with Ordinary','').replace(' ∀[',' where [')
        yield tool,'Historical',initial,('5:6','operand checking failed (code 4)')


def without_helper(text):
    return text[:text.index('proc decide(')]+text[text.index('proc exercise('):]


def baseline():
    tool = use('Prior',profile='base')
    yield tool,'Literal',draft,('23:5',reading)
    yield tool,'Concrete',concrete,('22:5',generic)
    yield tool,'Semicolon',installed_edit,('22:5',generic)
    yield tool,'NoCall',concrete[:concrete.index('proc exercise(')]+'behave @print(7:UInt64);\n',('22:5',generic)
    yield tool,'Selected',one(without_helper(concrete),line,'    behave @print(plus(read()));'),values
    for i,actual in enumerate(('read','plus','change')):
        single = concrete[:concrete.index('    action x:')] + concrete.splitlines(True)[21+i]
        single += '    write:const bool in G) -> UInt64 ∀[const owner G] {return 4:UInt64}\n'
        single += concrete[concrete.index('proc exercise('):].replace('read,plus,change,', actual+',')
        yield tool,actual,single,('34:19' if i==1 else '22:5',generic)


def extra_calls(*args):
    return one(draft,line,'\n'.join(line.replace(operands,a) for a in args))


def readonly_body(src):
    return src.replace('-> ref UInt64','-> ref const UInt64').replace('ref saved =','const ref saved =')


def rejects():
    no = one(readonly_body(concrete),'exercise(false);\n','')
    yield 'Untaken',no
    yield 'Unused',one(no,'exercise(true);','behave @print(7:UInt64);')
    yield 'WrongOwner',loans.wrong_owner(concrete)
    yield 'WrongBit',one(concrete,line,'    own region e:Arena <- make region {};\n'+
        '    const ref control = make Pick in e { current = make Counter in e { value <- 41:UInt64 }; next = make Counter in e { value <- 49:UInt64 }; post <- write };\n'+line.replace('pick.post','control.post'))
    yield 'PassValue',one(concrete,operands,'read,plus,plus,pick.post')
    yield 'PassWrite',one(concrete,operands,'read,change,change,pick.post')
    yield 'PassBoth',one(concrete,operands,'read,change,plus,pick.post')
    yield 'Copy',one(concrete,'ref saved =','val saved <-')
    yield 'ReadonlyActual',concrete.replace('-> ref UInt64','-> ref const UInt64',1).replace('read:[-> ref UInt64','read:[-> ref const UInt64')

reverse = 'read,change,plus,pick.post'
two_writes = 'read,change,change,pick.post'
two_reads = 'read,plus,plus,pick.post'
repeat_answer = '50 50 50 49 0 50 50 49 50 1'
split_answer = '50 50 50 50 0 50 50 49 49 1'
repeat = extra_calls(operands,operands)
split = extra_calls(operands,reverse)
reverse_split = extra_calls(reverse,operands)
# Replacing only the value action leaves the checked shape unchanged.
alt = one(repeat,'data Increment',
          'data Other {}\nconst proc Other.(())(n:UInt64) -> UInt64 { return n + 9:UInt64 }\ndata Increment')
alt = one(alt,line+'\n'+line,line+'''
    const ref more = make Other in g {};
    action morePlus:[UInt64 -> UInt64] with Ordinary in g = more;
'''+line.replace('plus','morePlus'))
