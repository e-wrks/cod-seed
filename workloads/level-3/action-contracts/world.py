"""Finite comparison of declaration checks. No runtime fallback or policy by spelling."""
from dataclasses import dataclass
from pathlib import Path
import re

here = Path(__file__).resolve().parent
# Canonical identities model distinct declarations, including a same-spelled import.
trace = ('Policy', 'trace')
other = ('Replica', 'trace')
input_rule = ('Session','input_rule')
monad = ('Monad','Monad')
alternative = ('Monad','Alternative')
parser = ('Reader','Parser')
index = ('Reader','TextParser')
heads = {monad: (), alternative: (), parser: (monad, alternative)}
symbols = {'@input_rule':input_rule, '@trace':trace, '@log':trace, '@wrong':other}


@dataclass(frozen=True)
class Entry:
    origin: tuple
    needs: frozenset
    tag: int


class Problem(Exception):
    pass


def expect(reason, operation):
    try:
        operation()
    except Problem as failure:
        assert failure.args[0] == reason, failure
    else:
        raise AssertionError(reason)


def close(head, requirements, path=()):
    if head in path:
        raise Problem('cycle')
    answer = {head}
    for requirement in requirements.get(head, ()):
        answer.update(close(requirement, requirements, path+(head,)))
    return answer


def implementation(text, uses, exact=False):
    # Applied header only. Discharge each helper call before union.
    match = re.fullmatch(r'export knowhow Parser\[TextParser\](?: with \(([^)]*)\))?', text)
    if not match:
        raise Problem('implementation only')
    inferred = frozenset().union(*(needs-local for needs,local in uses))
    if match[1] is None:
        return inferred
    written = frozenset(symbols[word.strip()] for word in match[1].split(','))
    if not inferred <= written:
        raise Problem('underdeclared', inferred-written)
    if exact and written != inferred:
        raise Problem('unused')
    return written


def prove(world, head, family):
    # Alternatives at the same demand, including aliases of one implementation.
    found = {}
    for needed in sorted(close(head,heads)):
        choices = {v.origin:v for v in world.get((needed,family), [])}
        if not choices:
            raise Problem('absent',needed)
        if len(choices) > 1:
            raise Problem('overlap',needed)
        found[needed] = next(iter(choices.values()))
    return found[head]


def select(world, methods, closure):
    ready = []
    for head in methods:
        try:
            entry = prove(world,head,index)
        except Problem as exc:
            if exc.args[0] != 'absent':
                raise
            continue
        ready.append((close(head,heads) if closure else {head},entry))
    best = [e for x,e in ready if not any(x < y for y,_ in ready)]
    if len(best) != 1:
        raise Problem('ambiguous' if best else 'absent')
    return best[0]


def invoke(entry, installed):
    if not entry.needs <= installed:
        raise Problem('missing supply')
    return entry.tag


def compare():
    header = 'export knowhow Parser[TextParser]'
    plain = [({input_rule},set())]
    written = header+' with (@input_rule)'
    assert implementation(header,plain) == implementation(written,plain) == {input_rule}
    inherited = plain + [({trace},set())]
    assert implementation(header,inherited) == implementation(header+' with (@log, @input_rule)',inherited)
    expect('underdeclared',lambda: implementation(written,inherited))
    expect('underdeclared',lambda: implementation(header+' with (@input_rule, @wrong)',inherited))
    assert implementation(written,plain+[({trace},{trace})]) == {input_rule}
    expect('underdeclared',lambda: implementation(written,plain+[({trace},{trace}),({trace},set())]))
    extra = header+' with (@input_rule, @trace)'
    assert implementation(extra,plain) == {input_rule,trace}
    expect('unused',lambda: implementation(extra,plain,True))
    for bad in ['export knowhow Parser[M] where [Monad[M]] with (@trace)', 'proc p() with (@trace)']:
        expect('implementation only', lambda: implementation(bad,plain))
    expect('cycle',lambda: close(parser,dict(heads)|{monad:(parser,)}))
    base = Entry(('Lib',1),frozenset(),41)
    choice = Entry(('Lib',2),frozenset(),55)
    special = Entry(('Impl',1),implementation(header,inherited),71)
    world = {(monad,index):[base], (alternative,index):[choice]}
    expect('absent',lambda: prove(world,parser,index))
    for order in [(monad,parser),(parser,monad)]:
        for closed in [False,True]:
            assert invoke(select(world,order,closed),set()) == 41
    world[parser,index] = [special, special]
    for absent in [monad,alternative]:
        expect('absent',lambda: prove({k:v for k,v in world.items() if k[0]!=absent},parser,index))
    for order in [(monad,parser),(parser,monad)]:
        expect('ambiguous',lambda: select(world,order,False))
        winner = select(world,order,True)
        expect('missing supply',lambda: invoke(winner,{input_rule,other}))
        assert invoke(winner,{input_rule,trace}) == 71
    world[parser,index].append(Entry(('Independent',1),frozenset(),9))
    expect('overlap',lambda: select(world,(parser,monad),True))
    # An optional fallback is not an edge in the head prerequisite graph.
    seal, serial = ('Vendor','SameSeal'), ('Vendor','HasSerial')
    for source in ['Direct','Derived']:
        world[seal,index] = [Entry((source,1),frozenset(),10)]
        world[serial,index] = [Entry(('Plant',2),frozenset(),11)]
        expect('ambiguous',lambda: select(world,(seal,serial),True))
    print('Model: declared sets ambiguous, prerequisite closure 71, missing supply terminal, no Parser 41')
    print('Model: alias, overlap, cycle, independent prerequisites, unused superset and fallback controls passed')


def environment(w, case):
    # Legacy syntax for just the tested scalar environment. The
    # single outgoing invocation reaches observe. Construction reads build.
    src = here/'native'
    incoming = 'symbol supply is unproved'
    raw = (src/'Environment.cod').read_text()
    case('Omitted',raw,error=incoming,blame='Omitted.cod:8:')
    scoped = (src/'Scope.cod').read_text()
    case('Scoped',scoped,'41 90 42 41 90 41')
    (w/'Signals.cod').write_text('export symbol @trace:UInt64;\n')
    alias = scoped.replace('@trace','@renamed').replace('val symbol @renamed:UInt64;',
        'using "./Signals.cod" var @trace as @renamed;\nval symbol @trace:UInt64;')
    case('Alias',alias,'41 90 42 41 90 41')
    case('Homonym',alias.replace('effect @renamed <- 1','effect @trace <- 1'),error=incoming)
    case('Factory',scoped.split('    effect @trace <- 1')[0]+'}\ntest();')
    for symbol in ['trace','build']:
        case('Missing'+symbol,re.sub('    effect @'+symbol+r' <- [0-9]+:UInt64;', '', scoped),
             error=incoming,blame=':39:1:')
    from commitment import under_view
    visits = '100201 100300 100201 100201301 100201300'
    # Concrete scalar and view requirements are carried in legacy action
    # signatures. The extra use is transitive via note(), after construction.
    case('OuterInner',under_view(),visits)
    case('LocalTrace',under_view(add_trace=True,local=True),visits)
    case('PublishedTrace',under_view(add_trace=True,publish=True,supply=True),visits)
    case('LateSupply',under_view(add_trace=True,publish=True),error=incoming,blame=':168:15:')
    case('ShortSignature',under_view(add_trace=True,supply=True),error=incoming,blame=':43:1:')
    visible = (src/'Family.cod').read_text()
    case('Union', visible, error=incoming)
    case('Alone', re.sub(r'proc pick\(value:bool\).*\n','',visible),'41 42')
    case('Supplied',visible.replace('    behave @print(pick(42','    effect @trace <- 9:UInt64;\n    behave @print(pick(42'),'41 42')
    tail = (here.parents[1]/'level-2/tail-transfer/Mode.cod').read_text()
    case('Restored',tail,'21')
    case('Lost',tail.replace('    effect @mode <- 1:UInt64',''),error=incoming)
    case('StandaloneProc',(src/'Proc.cod').read_text(),error='operand checking failed (code 1)',blame='StandaloneProc.cod:2:23:')



def ranking(w, case):
    """Emit both requirements lists, never the selected overload."""
    for name in ['Heads', 'Rules', 'Trace']:
        (w/(name+'.cod')).write_text((here/'rank'/(name+'.cod')).read_text())
    rules = (w/'Rules.cod').read_text()
    case('WithList',rules.replace('Parser[Policy] {','Parser[Policy] with (@trace) {'),
         error='source read failed (code 30)',blame=':10:31:')
    client = (here/'rank/Caller.cod').read_text()
    source = (here/'rank/Select.cod').read_text()
    imports, ordinary, specific = source.split('export proc ')
    missing = client.replace('effect @trace <- 30:UInt64;', '')
    # These native calls use a fixed Policy with two loans. The full
    # operation-level action signatures remain independent compiler probes.
    for i in (0,1):
        def emit(method):
            bodies = [ordinary,method]
            (w/'Select.cod').write_text(imports+''.join('export proc '+b for b in bodies[i:]+bodies[:i]))
        emit(specific)
        case('Literal'+str(i),client,error='ambiguous ordinary',blame=':7:12:')
        case('NoTieBreak'+str(i),missing,error='ambiguous ordinary',blame=':7:12:')
        expanded = ', '.join(name+'[M]' for _,name in sorted(close(parser,heads)))
        emit(specific.replace('Parser[M]',expanded))
        case('Closure'+str(i),client,'71')
        case('Alternate'+str(i),client.replace('30:UInt64','1:UInt64'),'42')
        case('NeedsTrace'+str(i),missing,error='symbol supply is unproved',blame=':10:15:')
        case('OnlyParents'+str(i),missing.replace(', Parser }',' }'),'41')
    # Keep the one-input limit distinct.
    for name in ['Heads','Rules','Select']:
        f = w/(name+'.cod')
        unary = re.sub(r', b:const (?:Policy|M) in R|, const owner R','',f.read_text())
        f.write_text(unary.replace('(a,b)','(a)'))
    case('Unary',client.replace('inspect(p,p)','inspect(p)'),error='generic call instantiation')


if __name__ == '__main__':
    compare()
