"""Replay each native boundary. Generate the role permutations from Readers."""
import argparse
from collections import Counter
from itertools import product
from pathlib import Path
import re
import subprocess
import tempfile

here = Path(__file__).resolve().parent
p = argparse.ArgumentParser()
p.add_argument('booter', type=Path)
p.add_argument('stage', choices=('base','scope','trial'))
args = p.parse_args()
tool = args.booter.resolve()
modes = ['--check-declarations', '--emit-c-provider', '--run']
counts = Counter()
later = 'func later() -> UInt64 { return (2:Int64) }\n'


def migrated(name):
    text = (here.parent / 'action-invocation-labels' / (name + '.cod')).read_text()
    return re.sub(r'where \[((?:const )?owner )', r'∀[\1', text)


roots, field, slot, stored, replaced = map(migrated, ['Roots','Field','Slot','Stored','Replaced'])
readers = (here / 'Readers.cod').read_text()


def observe(src, output=None, *, errors=(), notes=()):
    assert (output is not None) != bool(errors)
    for mode in modes:
        with tempfile.TemporaryDirectory() as folder:
            d = Path(folder)
            source = d / 'Test.cod'
            source.write_text(src)
            out = d / 'provider'
            out.mkdir()
            cmd = [tool, mode, source] + ([out] if mode == '--emit-c-provider' else [])
            proc = subprocess.run(cmd, text=True, capture_output=True, timeout=60)
            text = proc.stderr.replace(str(source) + ':', '')
            actual = [s for s in text.splitlines() if ': error:' in s]
            expected = errors[:1] if mode == '--run' else errors
            if expected:
                good = (proc.returncode in (1, 2, 8) and not proc.stdout and not list(out.iterdir())
                        and len(actual) == len(expected) and all(line.startswith(loc + ': error:') and why in line
                            for line, (loc, why) in zip(actual, expected)) and all(note in text for note in notes))
            else:
                good = (proc.returncode == 0 and not actual and
                        proc.stdout.split() == (output.split() if mode == '--run' else []))
                if mode == '--emit-c-provider':
                    good = good and all((out / ('cod_providers.' + ext)).stat().st_size for ext in ['c', 'h'])
            if not good:
                raise SystemExit(f'{cmd} expected {output or expected} {notes}, got {proc.returncode}\n{proc.stdout}{text}\n{src}')
            counts[mode, 'accept' if output is not None else 'reject'] += 1


def reject(src, location, reason, *notes):
    observe(src, errors=[(location, reason)], notes=notes)


def reference():
    observe(roots, '41')
    observe(replaced, '59')
    if args.stage == 'base':
        for src, loc in [(field,'3:22'),(slot,'11:22'),(readers,'18:5'),(stored,'26:22')]:
            reject(src, loc, 'action signatures and receiver')
    else:
        observe(field, '')
        if args.stage == 'scope':
            for src, loc in [(slot,'19:22'),(readers,'32:23'),(stored,'38:25')]:
                reject(src, loc, 'generic call instantiation')


def shape(backward, reverse, labels='LR'):
    # Bind actuals by component, then expose the declared order.
    before, after = labels[::(-1 if backward else 1)]
    a, b = labels[::(-1 if reverse else 1)]
    pair = f'Roots[{before},{after}]'
    return f'[view {pair} -> {pair} ∀[const owner {a}, const owner {b}]]', (before,after), (a,b)


def variant(source, target, trees, spelling, *, explicit=False, direct=False):
    src = readers
    left, right, first, second = {'x,y':('a','b',41,31), 'x,z':('a','a',41,43), 'y,x':('b','a',31,41)}[trees]
    src = src.replace('roots(x,y)',f'roots({trees})').replace('== 41 &&','== %d &&' % first).replace('== 31;',f'== {second};')
    clauses = []
    for field_name, local, signature, original in [('other','saved',source,shape(True,False)),
                                                   ('direct','current',target,shape(False,False))]:
        decl, inputs, labels = signature
        src = src.replace(f'action {field_name}:' + original[0], f'action {field_name}:' + decl)
        if explicit:
            src = src.replace(f'action {local} =', f'action {local}:{decl} with Parsing in g =')
        if direct:
            src = src.replace(f'{local}(split)', f'slots.{field_name}(split)')
        owners = dict(zip(inputs,[left,right]))
        args = [owners[k] if spelling == 0 else owners[k] + ' -> ' + k for k in labels]
        if spelling == 2:
            args.reverse()
        clauses.append('[' + ','.join(args) + ']')
    src = src.replace('where [a,b]', 'where TARGET').replace('where [b,a]', 'where ' + clauses[0])
    return src.replace('where TARGET','where ' + clauses[1]), str(first), clauses


def matrix():
    shapes = [shape(a,b) for a,b in product([False,True], repeat=2)]
    for source,target,trees,spelling in product(shapes,shapes,['x,y','x,z','y,x'],range(3)):
        src, value, clauses = variant(source,target,trees,spelling)
        observe(src,value)
        # The source declaration can disagree about positional order or
        # component names. Check every crossed clause that changes an owner.
        if spelling == 0:
            different = clauses[0] != clauses[1]
        else:
            different = source[1] != target[1] and trees != 'x,z'
        if different:
            wrong = src.replace('current(split) where ' + clauses[1], 'current(split) where ' + clauses[0])
            first_label = source[2][1 if spelling == 2 else 0]
            site = '41:49' if spelling and first_label != target[2][0] else '41:42'
            reject(wrong,site,'actual owner disagrees')
    for explicit,direct in [(False,False),(True,False),(False,True)]:
        for spelling in range(3):
            for names in ['LR','XY']:
                src,value,_ = variant(shape(True,False,names),shape(False,False),'x,y',spelling,
                                      explicit=explicit,direct=direct)
                observe(src,value)


def check_labels():
    unknown = 'no parameter with this label'
    disagree = 'actual owner disagrees'
    reject(slot.replace('with Parsing in G','with Parsing in N'), '11:89', 'name binding failed')
    reject(slot.replace('scratch -> N','scratch -> K'), '20:41', unknown)
    reject(slot.replace('scratch -> N','g -> N'), '20:30', disagree)
    reject(readers.replace('[a,b]', '[a -> L,b -> L]'), '41:54', 'more than once')
    for a,b,loc in [('[a,b]','[b,a]','41:42'),('[b,a]','[a,b]','40:39'),
                    ('[a,b]','[b -> L,a -> R]','41:42'),('[b,a]','[a -> L,b -> R]','40:39'),
                    ('[a,b]','[a -> R,b -> L]','41:49')]:
        reject(readers.replace(a,b),loc,disagree)
    for a,b,loc,why in [('n -> N','n -> C','44:41',unknown), ('p -> B','p -> P','57:49',unknown),
                        ('n2 -> C','p2 -> C','53:54',disagree),('p2 -> P','p -> P','55:37',disagree)]:
        reject(stored.replace(a,b),loc,why)
    reject(readers.replace('make Readers in g','make Readers in a'),'32:23',disagree)
    reject(stored.replace('in g { step <- 7','in s { step <- 7').replace('in g = replacement','in s = replacement'),
           '42:5',disagree)
    reject(stored.replace('in g = storage.reader','in s = storage.reader'), '39:5',disagree)
    mismatch = 'operand does not match'
    reject(slot.replace('∀[owner N]] with Parsing in G','∀[const owner N]] with Parsing in G'), '19:22',mismatch)
    reject(readers.replace('type Parsing;', 'type Parsing; type Other;').replace(
        'with Parsing in G','with Other in G'),'32:23',mismatch)


def output_dependency():
    flip = """
data Flip[owner G] <: Parsing { n:UInt64 }
proc (const Flip in G).(())(view pair:Roots[U,V]) -> Roots[V,U] ∀[const owner V,const owner G,const owner U] {
    return { pair.after -> before, pair.before -> after }
}
"""
    prefix = readers[:readers.index('    action saved')].replace('data Readers',flip+'data Readers') + """    const ref flip = make Flip in g { n <- 1:UInt64 };
    action wrong:[view Roots[R,L] -> Roots[L,R] ∀[const owner L,const owner R]] with Parsing in g = flip;
"""
    observe(prefix + """    view split := roots(x,y);
    view swapped := wrong(split) where [b,a];
    assert swapped.before.atom == 31 && swapped.after.atom == 17;
    return 41:UInt64
}
behave @print(compare());
""", '41')
    reason = 'action result component depends on a different input owner'
    later_error = ('46:33','does not match the required return type')
    src = prefix + '    const ref bad = make Readers in g { direct = wrong; other = inspect };\n    return 41:UInt64\n}\n' + later
    observe(src, errors=[('43:21',reason),later_error],
            notes=['requires the input role L', 'uses the input role R'])
    # Permute the written source and destination independently. Only the
    # source result swaps the two input occurrences.
    shapes = [shape(a,b) for a,b in product([False,True], repeat=2)]
    for source,target in product(shapes,repeat=2):
        a,b = source[1]
        original = '[view Roots[R,L] -> Roots[L,R] ∀[const owner L,const owner R]]'
        swapped = source[0].replace(f'-> Roots[{a},{b}]',f'-> Roots[{b},{a}]')
        wrong = prefix.replace('wrong:' + original,'wrong:' + swapped).replace(
            'direct:' + shape(False,False)[0], 'direct:' + target[0])
        src = wrong + '    slots.direct = wrong;\n    return 41:UInt64\n}\n' + later
        observe(src, errors=[('43:5',reason),later_error],
                notes=['requires the input role ' + target[1][0],'uses the input role ' + target[1][1]])


def replacement():
    observe(stored,'59')
    observe(stored.replace('action saved:[view Context[S,P,N] -> Parsed[S,N] ∀[const owner S,owner P,owner N]]'
                           ' with Parsing in g = storage.reader;', 'action saved = storage.reader;').replace(
        'n -> N','n -> C').replace('p2 -> P','p2 -> B'), '59')
    # Two different entries. A stale tag would add two or six, never one then seven.
    extra = stored[stored.index('data Parse['):stored.index('data Cell[')].replace(
        'Parse[','Long[').replace('const Parse in','const Long in').replace('self.step','self.step + 5:UInt64')
    observe(stored.replace('data Cell[',extra+'data Cell[').replace(
        'make Parse in g { step <- 7','make Long in g { step <- 2'), '59')


def two_labels():
    decl = """data Slot[owner G] {
    action task:[view Context[N] -> UInt64 ∀[owner N]] with Parsing in G,
    action other:[view Context[D] -> UInt64 ∀[owner D]] with Parsing in G,
}
"""
    pair = slot[:slot.index('data Slot')] + decl + slot[slot.index('proc example'):slot.index('    const ref slot')] + """    const ref slot = make Slot in g { task = a; other = a };
    val first <- slot.task(c) where [scratch -> N];
    assert first == 41;
    return slot.other(c) where [scratch -> D]
}
behave @print(example());
"""
    observe(pair,'41')
    for replacement in ['',' where [scratch]']:
        observe(re.sub(r' where \[scratch -> [ND]\]',replacement,pair),'41')
    for a,b,loc in [('N','D','23:49'),('D','N','25:44')]:
        reject(pair.replace('scratch -> '+a,'scratch -> '+b),loc,'no parameter with this label')


def receiver_access():
    proc = 'proc refresh(ref slot:Slot in G) -> void ∀[const owner G] { slot.op = slot.op }'
    writable = slot.replace('proc example', proc + '\nproc example').replace('return slot.op', 'refresh(slot);\n    return slot.op')
    observe(writable,'41')
    reject(writable.replace('ref slot:Slot','slot:const Slot'),'12:65','code 7')


def lifetime():
    survive = (here/'Survive.cod').read_text()
    observe(survive,'59')
    # With separate ordinary loans the earlier re-offer gate still stops.
    split = survive[:survive.index('view Pair')] + survive[survive.index('proc wrap'):]
    split = split.replace('view loan:Pair[S,N]', 'text:const Source in S, ref tree:Tree in N').replace(
        'context(loan.text,pos,loan.tree)', 'context(text,pos,tree)').replace(
        'view live := pair(src,out);\n    view answer := wrap(live)', 'view answer := wrap(src,out)')
    reject(split,'38:14','lexical record is outside')
    observe(split.replace('result.source -> source, result.root -> root','text -> source, tree -> root'),'59')
    dead = survive.replace('view it := context(loan.text,pos,loan.tree);',
        'const ref dead = make Tree in p { next = null; atom <- 0:UInt64; first <- 0:UInt64; past <- 0:UInt64 };\n'
        '    view it := context(loan.text,pos,dead);').replace('N -> C','p -> C')
    reject(dead,'41:39','code 5')
    need = slot.replace('region R','val symbol @trace:UInt64;\nregion R').replace('+ self.n','+ @trace')
    reject(need,'23:15','supply is unproved')
    observe(need.replace('return slot.op','effect @trace <- 1:UInt64; return slot.op'),'41')
    observe(readers.replace('slots.direct = saved;', 'slots.direct = slots.other;'), '41')
    observe(readers.replace('slots.direct = saved;',
            'const ref next = make Readers in g { direct = saved; other = saved };').replace(
            'current = slots.direct','current = next.direct'), '41')
    observe(readers.replace('action current = slots.direct;',
            'action current = slots.direct; current = slots.other;'), '41')


reference()
if args.stage == 'trial':
    observe(slot,'41')
    observe(slot.replace('scratch -> N','scratch'),'41')
    observe(slot.replace(' where [scratch -> N]',''),'41')
    two_labels()
    check_labels()
    receiver_access()
    lifetime()
    output_dependency()
    replacement()
    matrix()
print(args.stage, dict(counts))
