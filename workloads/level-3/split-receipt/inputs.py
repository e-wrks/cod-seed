"""Complete #77 inputs and single-change comparisons."""
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'bind-passability'))
import clients as bp
from clients import one
from verify import verify
from observe import link

ordinary = (here/'Ordinary.cod').read_text()
scorer = (here/'Scorer.cod').read_text()
direct = ordinary.replace('where [','∀[')
answer = '5212 5512 5518'
nominal = one(scorer,'cap Ordinary;', 'type Ordinary;').replace('[owner G] {','[owner G] <: Ordinary {')
legacy = nominal.replace('∀[','where [')
shared = 'make Tree in s'
selection = next(line for line in scorer.splitlines() if 'action score:' in line)
declarations = '    own region s:Arena'
later = bp.later


def share(src):
    return one(src,'make Tree in n',shared)


def cross(src):
    return one(src,' -> Parsed[S,N]',' -> Parsed[N,S]')


def escape(src):
    temp = '    const ref temp = make Tree in scratch { next = null; first <- 0:UInt64; past <- 2:UInt64 };\n'
    return one(src, '    return { bytes -> source, root -> root,',temp+'    return { bytes -> source, temp -> root,')


def narrow(src):
    return one(one(src,'item:const Parsed[S,N]', 'item:const Parsed[S,S]'),
               'const owner G, const owner N, const owner S','const owner G, const owner S')


def unused(src):
    return src[:src.index(declarations)]+'    behave @print(7:UInt64)\n}\nexercise();\n'


def explicit(src, args):
    return src.replace('score(item)', 'score(item) where ['+args+']')


def installed():
    yield 'Ordinary',ordinary
    yield 'Shared',share(ordinary)
    yield 'Cross',share(cross(ordinary))
    yield 'Scratch',escape(ordinary)
    yield 'Scorer',scorer
    yield 'Historical',legacy


def reordered(src):
    return one(src,'const owner G, const owner N, const owner S','const owner G, const owner S, const owner N')


def renamed(src):
    return one(one(src,'item:const Parsed[S,N]', 'item:const Parsed[Bytes,Nodes]'),
               'const owner G, const owner N, const owner S','const owner G, const owner Nodes, const owner Bytes')


def mutate(src):
    return one(src,'    root.past <- 8:UInt64;', '    scorer.bias <- 100:UInt64;\n    root.past <- 8:UInt64;')


def pair(src, first_shared=False, labels=False):
    """Keep both receipts. Change the bias and edit both stores after the second parse."""
    pre = src[:src.index(declarations)]
    region = '''    own region s:Arena <- make region {};
    own region n:Arena <- make region {};
    own region t:Arena <- make region {};
'''
    split = '''    const ref bytes = make SourceBytes(1:UInt64,52:UInt8) in s;
    const ref root = make Tree in n { next = null; first <- 9:UInt64; past <- 9:UInt64 };
    view item := parse(bytes,root);
    behave @print(score(item));
'''
    same = '''    const ref more = make SourceBytes(1:UInt64,52:UInt8) in t;
    const ref second = make Tree in t { next = null; first <- 7:UInt64; past <- 7:UInt64 };
    view again := parse(more,second);
    behave @print(score(again));
'''
    first, second = (same,split) if first_shared else (split,same)
    result = pre + region + first
    if selection in src:
        result += '    scorer.bias <- 100:UInt64;\n'
    result += second + '''    bytes[0:UInt64] <- 55:UInt8;
    second.past <- 6:UInt64;
    behave @print(score(item));
    behave @print(score(again));
    root.past <- 8:UInt64;
    more[0:UInt64] <- 57:UInt8;
    behave @print(score(again));
    behave @print(score(item))
}
exercise();
'''
    if labels:
        result = explicit(result,'n -> N,s -> S').replace('score(again)','score(again) where [t,t]')
    return result


def grow(src,width,regions):
    """Grow after receipt and before later reads. One large allocation in each indicated owner."""
    src = one(src,'region Arena', 'array Growth[UInt64]:UInt8\nregion Arena')
    for owner in regions:
        declaration = 'own region '+owner+':Arena <- make region'
        src = one(src,declaration,declaration+f'(128:UInt64 -> capacity_hint,{width}:UInt64 -> ptr_bits)')
    before = '    bytes[0:UInt64] <-'
    entries = ''.join(f'    const ref grow{owner} = make Growth(1048576:UInt64,7:UInt8) in {owner};\n' for owner in regions)
    return one(src,before,entries+before)


def trace(src):
    src = one(src, 'region Arena','proc "C" mark(n:UInt64) -> UInt64;\nregion Arena')
    src = one(src,'    own region scratch:', '    mark(10:UInt64):void;\n    own region scratch:')
    src = one(src,'defer { (root.past <- 2:UInt64):void }','defer { (root.past <- 2:UInt64):void; mark(11:UInt64):void }')
    src = one(src,'    return self.bias', '    mark(20:UInt64):void;\n    return self.bias')
    return one(src,selection,selection+'\n    mark(1:UInt64):void;')


def offsets(src):
    return one(src,'(item.source[item.first]:UInt64) * 100:UInt64 + ','')


def redirected(src):
    """Locate the independent alias stop before this redirection could run."""
    prefix = '    view item := parse(bytes,root);'
    src = one(src,prefix,'''    const ref spare = make Tree in n { next = null; first <- 3:UInt64; past <- 70:UInt64 };
    ref cursor = root;
    view item := parse(bytes,cursor);
    cursor = spare;
    cursor.past <- 90:UInt64;''')
    return one(src,'    behave @print(score(item))\n','    behave @print(score(item));\n    behave @print(cursor.past)\n')


def required(src, local=False):
    src = one(src,'cap Ordinary;', 'val symbol @fee:UInt64;\ncap Ordinary;')
    src = one(src,'    return self.bias', ('    effect @fee <- 3:UInt64;\n' if local else '') +
              '    return @fee + self.bias')
    return one(src,selection,'    effect @fee <- 9:UInt64;\n'+selection)


def fixed(src):
    return one(one(src, 'item:const Parsed[S,N]', 'item:const Parsed[S,G]'),
               'const owner G, const owner N, const owner S','const owner G, const owner S')


def different(src):
    return one(src,selection,'    own region other:Arena <- make region {};\n'+selection.replace(' in g',' in other'))


def stale(src):
    return src.replace('score(item)','score(item) where [n,s]',1)


def needs_allocation(src):
    return one(src,'const owner G, const owner N, const owner S','const owner G, owner N, const owner S')


# Isolate the earlier declaration limit before the parser or scorer is used.
context = (bp.level/'bind-lifetime/Probe.cod').read_text().split('view Parsed')[0] + 'behave @print(7:UInt64);\n'


def layout(owners):
    """Two different targets of each type. Either owner can also hold Inspect."""
    text = pair(scorer)
    text = one(text, '    own region s:Arena <- make region {};\n','')
    text = one(text, '    own region t:Arena <- make region {};\n','')
    for var, old, owner in zip(('bytes','root','more','second'),'sntt',owners,strict=True):
        decl = next(x for x in text.splitlines() if x.startswith('    const ref '+var+' ='))
        text = one(text,decl,one(decl,' in '+old,' in '+owner))
    return text
