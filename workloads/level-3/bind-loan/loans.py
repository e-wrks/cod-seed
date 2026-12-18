"""One fixed owner and a single loan of the selected counter word."""
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'bind-widening'))
from widths import bp,facade,one

ordinary=(here/'PickLoan.cod').read_text()
two=(here/'TwoPicks.cod').read_text()
proposal=(here/'PickBind.cod').read_text()
legacy=proposal.replace('{ Monad, Ordinary, (>>=) }','(>>=)').replace(' ∀[',' where [').replace(' with Ordinary in g',' in g')
edges='data Add <: Ordinary;\ndata Increment <: Ordinary;\n'
client=one(proposal.replace('Pick[owner G] {','Pick[owner G] <: Ordinary {'),'proc exercise',edges+'proc exercise')
read='    action read:[-> ref UInt64 in g] with Ordinary in g = pick;'
change='    action change:[ref UInt64 in g -> UInt64] with Ordinary in g = bump;'
preview='    action preview = read >>= plus;'
commit='    action commit = read >>= change;'
plans=preview+'\n'+commit
invoke=client[client.index('    if (write)'):client.index('    behave @print(old.value)')]
show='    behave @print(old.value);\n    behave @print(next.value)'
silent=one(client,invoke,'')
attached=one(silent,plans,'')
idle=one(attached,read,'')
read_only=one(attached,change,'')
saved='    ref saved = produce(pick);'
write='increment(saved) where [g]'
direct=one(client,plans,'    ref saved = read();').replace('preview()','plus(saved)').replace('commit()','change(saved)')
read_alone=one(read_only,show,'    ref saved = read();\n    behave @print(plus(saved));\n'+show)
normal='50 49 49 50 50 49'
doubled='50 49 49 50 49 50 50 50 49 50 50 50'
aliased='50 49 49 50 50 49 50 50 49 51 51 49'
def migrated(text):
    return text.replace('where [const owner G]','∀[const owner G]')


def only_increment():
    partial=one(idle,idle[idle.index('proc (Pick'):idle.index('data Add')],'')
    return one(partial,show,'    behave @print(change(old.value));\n'+show)


def readonly(s):
    return s.replace('-> ref UInt64','-> ref const UInt64')


def wrong_owner(s):
    s=one(s,'    const ref bump = make Increment in g','    own region e:Arena <- make region {};\n    const ref bump = make Increment in e')
    return one(s,change,change.replace('in g','in e'))

def cases():
    yield 'Loan',ordinary,normal
    yield 'Named',one(ordinary,'ref saved =','ref saved:UInt64 in g ='),normal
    inline=one(ordinary,saved+'\n','')
    yield 'Inline',inline.replace('increment(saved)','increment(produce(pick))').replace(
        'plus(saved)','plus(produce(pick))'),normal
    yield 'Cleanup',one(ordinary,'49:UInt64;','59:UInt64;'),'60 59 49 60 60 49'
    yield 'Edits',one(ordinary,saved,saved+'\n    old.value <- 71:UInt64;\n    next.value <- 83:UInt64;'),'72 71 83 72 72 83'
    yield 'Reread',one(ordinary,write,'increment(pick.current.value) where [g]'),'50 49 49 50 49 50'
    yield 'Twice',two,doubled
    yield 'Alias',one(two,'ref second = produce(pick)','ref second = saved'),aliased
    copy=one(ordinary,'ref saved =','val saved <-')
    yield 'Fixed',copy,('27:23','operand checking failed (code 6)')
    local=one(copy,write,'increment(saved)')
    yield 'Free',local,'50 49 49 50 49 49'
    yield 'Owner',one(local,'-> ref UInt64 in G','-> UInt64 in G'),'50 49 49 50 49 49'
    yield 'Before',one(local,'-> ref UInt64 in G','-> UInt64'),'42 49 49 42 49 49'
    frozen=readonly(ordinary).replace('ref saved =','const ref saved =').replace('exercise(true);','')
    yield 'Frozen',frozen,('27:23','operand checking failed (code 7)')
    yield 'ReadOnly',one(frozen,write,'plus(saved)'),'50 49 49'
    other=one(ordinary,'own region g:Arena','own region h:Arena <- make region {};\n    own region g:Arena')
    yield 'Other',other.replace('where [g]','where [h]').replace('exercise(true);',''),('28:23','operand checking failed (code 6)')


def alias(s,copy=False):
    second='saved' if copy else 'read()'
    return one(one(s,'    ref saved = read();',f'    ref saved = read();\n    ref second = {second};'),
               show,show+';\n    behave @print(change(second));\n'+show)


def swapped(s):
    return one(s,plans,commit+'\n'+preview)


def mark(s):
    s=one(s,'region Arena','proc "C" mark(n:UInt64) -> UInt64;\nregion Arena')
    s=one(s,'    defer {','    mark(10:UInt64):void;\n    defer {\n        mark(11:UInt64):void;')
    s=one(s,'{ return n +','{ mark(20:UInt64):void; return n +')
    s=one(s,'    n <-','    mark(30:UInt64):void;\n    n <-')
    return one(s,plans,plans+'\n    mark(1:UInt64):void;')


def cancel(s):
    failure=bp.load('Failure')
    s=one(s,'region Arena',failure[failure.index('using "std:exceptions"'):failure.index('region Arena')]+'region Arena')
    s=one(s,'        self.current = self.next','        self.current = self.next;\n        interrupt()')
    return one(s,invoke,'''    val pending <- 41:UInt64;
    try {
        if (write) { (pending <- commit()):void }
        else { (pending <- preview()):void }
    } catch (bad:const UnhandledDeferError) { behave @print(91:UInt64) };
    behave @print(pending);
''')


def replacement(source,receiver='self'):
    redirect=f'{receiver}.current = {receiver}.next'
    return one(source,redirect,redirect+f';\n        return {receiver}.current.value')


def sequence(source,first):
    second='preview' if first=='commit' else 'commit'
    return one(source,invoke,f'    behave @print({first}());\n    behave @print({second}());\n')


def writable_call():
    """Keep the ordinary producer, adapting only the writable continuation."""
    source=one(ordinary,'proc increment(', 'data Increment {}\nproc (const Increment in G).(())(')
    source=one(source,saved,'    const ref bump = make Increment in g {};\n'+change.replace(' with Ordinary','')+'\n'+saved)
    return one(source,write,'change(saved)')
