"""Build complete CoD callers from Probe and Trace. No rewriting by the compilers."""
from pathlib import Path

here = Path(__file__).resolve().parent
probe = (here/'Probe.cod').read_text()
instrumented = (here/'Trace.cod').read_text()
later = '\nfunc later() -> UInt64 { return (2:Int64) }\n'


def edit(src, old, new):
    assert src.count(old) == 1, old
    return src.replace(old,new)


def variant(src, form):
    if form == 'view':
        return src
    if form in ('parts', 'transfer', 'borrow'):
        call = 'score(item)' if form == 'borrow' else 'scoreParts(item.past,item.root)'
        keyword = 'return ' if form == 'parts' else 'effect return '
        return edit(src,'return score(item)',keyword + call)
    assert form == 'loan'
    for label in ('score(view item:const Parsed[S,N])', 'probe(view it:Context[S,P,N])'):
        src = edit(src,label + ' -> UInt64',label + ' -> ref const Tree in N')
    src = edit(src,'return item.past * 10:UInt64 + item.root.past','return item.root')
    if 'val pending' in src:
        return edit(src,'(pending <- probe(it)):void','''const ref answer = probe(it);
        behave @print(answer.past);
        (span.past <- 4:UInt64):void;
        (pending <- answer.past):void''')
    src = edit(src,'val answer <- probe(it)','const ref answer = probe(it)')
    return edit(src,'return answer','''behave @print(answer.past);
    (span.past <- 4:UInt64):void;
    return answer.past''')


def bound(name):
    prefix = (here/(name + '.inc')).read_text()
    if name in ('Receiver','Scalar'):
        test = instrumented
        caller = edit(test[test.index('    own region arena:'):], '    val pending <-',
                      '    effect @live = it;\n    val pending <-')
        caller = edit(caller, 'pending <- probe(it)', 'pending <- bound()')
    else:
        test = probe
        caller = test[test.index('    own region arena:'):test.index('    val answer <-')]
        if name == 'Full':
            caller = caller.replace(' in arena {',' in g {').replace(' in bytes;', ' in g;')
        caller += '''    behave @print(9:UInt64);
    effect @live = it;
    return bound()
}
behave @print(exercise());
'''
    return test[:test.index('proc probe(')] + prefix + caller


def anchored(src):
    src = edit(src,'probe(view it:Context[S,P,N])','probe(view it:Context[S,P,N],ref writable:Tree in N)')
    return edit(edit(src,'probe(it)','probe(it,span)'),'revise(it.node)','revise(writable)')


def alternate(src):
    """Same N, but choose a second tree at 8, outside the path revised to 3."""
    src = edit(src,'const ref node:Tree in N,','const ref node:Tree in N,\n    const ref spare:Tree in N,')
    src = edit(src,'ref node:Tree in N) -> Context','ref node:Tree in N, ref spare:Tree in N) -> Context')
    src = edit(src,'node -> node }','node -> node, spare -> spare }')
    src = edit(src,'    view it := context','''    const ref other = make Tree in arena { next = null; first <- 0:UInt64; past <- 8:UInt64 };
    view it := context''')
    return edit(edit(src,'parsing.issue, span);','parsing.issue, span, other);'),'it.node -> root','it.spare -> root')


def shared(src):
    return edit(src,' in bytes;', ' in arena;')


def schedule(src, width, move):
    capacity = 128 if move else 65536
    src = edit(src,'128:UInt64 -> capacity_hint',f'{capacity}:UInt64 -> capacity_hint, {width}:UInt64 -> ptr_bits')
    return src if move else edit(src,'1048576:UInt64','1:UInt64')


transfer = variant(probe,'transfer')
relay = probe[:probe.index('proc probe(')] + (here/'Relay.inc').read_text() + probe[probe.index('proc exercise'):]
sequence = edit(transfer, 'proc probe(', """proc sample(n:UInt64) -> UInt64 {
    behave @print(n);
    return n
}
proc probe(""")
sequence = edit(sequence,'scoreParts(item.past,item.root)','scoreParts(sample(item.past),item.root)')
sequence = edit(sequence,'        revise(it.node)',"""        revise(it.node);
        behave @print(item.past);
        behave @print(item.root.past)""")
reverse = edit(edit(transfer,'scoreParts(saved:UInt64, root:const Tree in N)',
                    'scoreParts(root:const Tree in N,saved:UInt64)'), 'scoreParts(item.past,item.root)', 'scoreParts(item.root,item.past)')
both = edit(edit(transfer,'proc probe(view','proc probe(ordinary:bool,view'),
            '    effect return score','    if (ordinary) return scoreParts(item.past,item.root);\n    effect return score')
both = edit(edit(edit(both,'proc exercise()','proc exercise(ordinary:bool)'), 'probe(it)','probe(ordinary,it)'),
            'behave @print(exercise());','behave @print(exercise(true));\nbehave @print(exercise(false));')
second = edit(transfer,'return saved * 10:UInt64 + root.past','effect return other(saved,root)') + '''
func other(saved:UInt64, root:const Tree in N) -> UInt64 ∀[const owner N] {
    return saved * 10:UInt64 + root.past
}
'''
expired = edit(transfer,'    view item := readOne(it);','''    own region scratch:Arena <- make region {};
    const ref local = make Tree in scratch { next = null; first <- 0:UInt64; past <- 9:UInt64 };
    view localContext := context(it.bytes,it.session,it.issue,local);
    view item := readOne(localContext);''')
loan = variant(probe,'loan')
slot = edit(loan.replace('ref const Tree in N ∀', 'ref const UInt64 in N ∀'),
            'return item.root','return item.past').replace('answer.past','answer')
write = edit(probe,'return item.past','(item.root.past <- 99:UInt64):void;\n    return item.past')
allocate = edit(probe,'return item.past','''const ref allocated = make Tree in N { next = null; first <- 2:UInt64; past <- 2:UInt64 };
    return item.past''')
full = bound('Full')
fields = bound('Fields')
operator = edit(fields,'proc exercise()', '''infix left 500 (>>=)
proc (>>=)(action producer:[view Context[S,P,N] -> Parsed[S,N] ∀[const owner S,owner P,owner N]] with Parsing in G,
           action consumer:[view const Parsed[S,N] -> UInt64 ∀[const owner S,const owner N]] with Parsing in G)
    -> action[-> UInt64] with Parsing in G ∀[owner G] {
    action both:[-> UInt64] with Parsing in G = make Bound in G { read = producer; scoreIt = consumer };
    return both
}
proc exercise()''')
operator = edit(operator,'action bound:[-> UInt64] with Parsing in g = make Bound in g { read = x; scoreIt = k };',
                'action bound = x >>= k;')


def sources():
    for form in ('view','parts','transfer','loan','borrow'):
        yield form, variant(probe,form)
    yield 'anchor', anchored(transfer)
    yield 'relay', relay
    yield 'sequence', sequence
    yield 'reverse', reverse
    yield 'both', both
    yield 'different', alternate(transfer)
    yield 'coincident', shared(transfer)
    for name in ('Receiver','Scalar'):
        yield name,bound(name)
        yield name+'Other',alternate(bound(name))
    mini = (here/'Mini.cod').read_text()
    yield 'mini',mini
    yield 'ordinaryMini', edit(''.join(line for line in mini.splitlines(True) if 'action x:' not in line),
                               'view item := x();','view item := answer();')
    yield 'scalarMini', (mini.replace('-> Item','-> UInt64').replace('return { 2:UInt64 -> past }','return 2:UInt64')
                         .replace('return { self.n -> past }','return self.n')
                         .replace('view item := x();','val item <- x();').replace('return item.past','return item'))
    bind = (here/'MiniBind.cod').read_text()
    yield 'miniBind',bind
    yield 'miniOrdinary',edit(bind,'    action bound = x >>= k;\n    return bound()',
                               '    view item := answer();\n    return item.past')
    yield 'miniScalarBind', (bind.replace('Read.(())() -> Item { return { self.n -> past } }',
                                          'Read.(())() -> UInt64 { return self.n }')
                            .replace('view item:const Item','item:UInt64').replace('return item.past *','return item *'))
    yield 'full',full
    concrete = edit(full,'action x:[-> Parsed[g,g]] with Parsing in g','const ref x')
    yield 'concrete',edit(concrete,'action k:[view const Parsed[g,g] -> UInt64] with Parsing in g','const ref k')
    yield 'alone',full.split('    action k:')[0] + '    return 0:UInt64\n}\n'
    yield 'fields',fields
    yield 'operator',operator
    yield 'again',second
    yield 'expired',expired
    yield 'slot',slot
    yield 'write',write
    yield 'mutableRoot',edit(transfer,'scoreParts(saved:UInt64, root:const Tree','scoreParts(saved:UInt64, ref root:Tree')
    yield 'slotWrite',edit(write,'item.root.past <-','item.past <-')
    yield 'strengthen',loan.replace('ref const Tree in N ∀','ref Tree in N ∀')
    yield 'allocate',allocate
    yield 'sharedAllocate',shared(allocate)


if __name__ == '__main__':
    import sys
    print(dict(sources())[sys.argv[1]],end='')
