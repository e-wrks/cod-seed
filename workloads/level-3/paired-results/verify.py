"""From the primary checkout run python3 -B workloads/level-3/paired-results/verify.py WORK."""
from collections import Counter
from itertools import product
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import resource
import sys

from model import model, contracts

here = Path(__file__).resolve().parent
root = here.parents[2]
work = Path(sys.argv[1]).resolve()
tool = work / 'base/build/bin/cod-booter'
check = work / 'base/build/pairs/check'
resource.setrlimit(resource.RLIMIT_STACK, (64 << 20, resource.getrlimit(resource.RLIMIT_STACK)[1]))
counts = Counter()


def fixture(name):
    return (here / (name + '.inc')).read_text()


support, pair, relay, span, client, wrapper, use, ready, steps = map(
    fixture, 'Support Pair Forward Span Client SpanClient Use Ready Steps'.split())
shared = '[const owner N within (X,Y)] Roots[N,N]'
wide = '[const owner L within (X,Y), const owner R within (X,Y)] Roots[L,R]'
later = 'func later() -> UInt64 { return (2:Int64) }\n'
fixed = 'Roots[X,X]'
together = '1 0 41 47 53 41 0 1 53 41 41 47'
both = '10 20 1 0 41 47 53 41 20 10 0 1 53 41 41 47'
single = '9 1 10 1 41 47 9 1 2 20 0 53 41'


def execute(command, label, **args):
    result = run(command, capture_output=True, text=True, **args)
    assert result.returncode >= 0, (label, command, result)
    return result


def trial(label, src, expected=None, *, native=False, errors=(), cost=False):
    """A failed checker never reaches the booter. Check the provider directory too."""
    with TemporaryDirectory(dir=work) as td:
        d = Path(td)
        path = d / 'Run.cod'
        path.write_text(src)
        out = d / 'provider'
        out.mkdir()
        how = 'native' if native else 'closed'
        cmd = [tool] if native else ['bash', here / 'run.sh', work, path]
        for mode in ('--check-declarations', '--emit-c-provider', '--run'):
            args = [mode, path] if native else [mode]
            if mode == '--emit-c-provider':
                args += [out]
            proc = execute(cmd + args, label)
            report = (label, mode, proc.returncode, proc.stderr, proc.stdout)
            if errors:
                assert proc.returncode in ((1, 8) if native else (8,)), report
                assert not proc.stdout and not list(out.iterdir()), report
                at = 0
                for fragment in errors:
                    at = proc.stderr.find(fragment, at)
                    assert at != -1, (fragment, report)
                    at += len(fragment)
            else:
                assert not proc.returncode and not proc.stderr, report
                if mode == '--emit-c-provider':
                    assert (out / 'cod_providers.c').exists(), report
                if mode == '--run':
                    assert proc.stdout.split() == expected.split(), (expected, report)
            counts[how, 'stop' if errors else 'pass'] += 1
        if cost:
            obj = d / 'use.o'
            if native:
                code = src
                cmd = [tool, path, obj]
            else:
                code = execute(cmd + ['--lower'], label).stdout
                cmd += ['--object', obj]
            assert not execute(cmd, label).returncode, label
            size = run(['size', obj], check=True, text=True, capture_output=True).stdout.splitlines()[-1]
            print(label, 'input / generated lines / text', len(src.splitlines()),
                  len(code.splitlines()), size.split()[0])


def fixed_owners(src):
    return (src.replace(shared, fixed).replace(wide, fixed).replace('Roots[Y,Y]', fixed)
            .replace('const owner X, const owner Y', 'const owner X').replace('make Tree in y', 'make Tree in x'))


def ordinary():
    trial('raw pair', support + pair + relay + use, native=True, errors=['source read failed (code 20)'] * 2)
    trial('raw span', support + span, native=True, errors=['source read failed (code 20)'])
    raw = support + steps + fixture('Action')
    trial('raw action', raw, native=True, errors=['source read failed (code 20)'] * 2)
    trial('fixed action', fixed_owners(raw), native=True, errors=['lexical record is outside'])
    trial('fixed pair', support + fixed_owners(pair + use.replace('forward(', 'readPair(')),
          together, native=True, cost=True)
    trial('fixed relay', support + fixed_owners(pair + relay + use), together, native=True, cost=True)
    trial('one fixed return cannot cover both', support + pair.replace(shared, fixed),
          native=True, errors=['operand checking failed (code 5)'])
    span_use = use.replace('readPair(first', 'span(first, second').replace('forward(', 'readPair(')
    trial('fixed span', support + fixed_owners(pair + span + span_use),
          '1 0 41 41 53 41 0 1 53 47 41 47', native=True, cost=True)
    echo = '''proc echo(view it:Roots[X,X], view other:Roots[Y,Y]) -> Roots[X,Y] ∀[const owner X, const owner Y] {
    return { it.before -> before, other.after -> after }
}
'''
    proj = use.replace('readPair(first, cached, fresh)', 'echo(cached,fresh)').replace(
        'forward(second, cached, fresh)', 'echo(fresh,cached)').replace('sameAtom(', 'sameOwner(')
    trial('split', support + echo + proj, '0 0 41 41 53 47 ' * 2, native=True)
    trial('split call', support + echo + proj.replace('sameOwner(a', 'sameAtom(a'),
          native=True, errors=['actual owner disagrees'])
    guard = '''proc checkPair(view pair:Roots[U,V]) -> bool ∀[const owner U, const owner V] {
    if (U is not V) return false;
    return sameAtom(pair.before, pair.after)
}
'''
    trial('owner refinement', support + guard + echo + proj.replace('sameOwner(a.before, a.after)', 'checkPair(a)'),
          native=True, errors=['operand checking failed (code 5)'])
    dead = '''proc bad(view it:Roots[X,X]) -> Roots[X,X] ∀[const owner X] {
    own region z:Area <- make region {};
    const ref scratch = make Tree in z { next = null; atom <- 41:UInt64 };
    return { it.before -> before, scratch -> after }
}
'''
    trial('dead', support + dead, native=True, errors=['operand checking failed (code 5)'])
    pub = support + fixture('Publication')
    trial('pending', pub, '90 90 1 100 90 90 99 41', native=True)
    trial('still calls second', pub.replace('Roots[X,Y]', fixed).replace('b.after ->', 'a.after ->'),
          '90 90 1 82 90 90 99 41', native=True)


def rejected(label, src, site, why):
    line, col = src[:src.index(site)].count('\n') + 1, len(src[:src.index(site)].split('\n')[-1]) + 1
    error = f'{line}:{col}: error: {why}'
    trial(label, src, errors=[error])
    trial(label + ' later', src + later, errors=[error, f'{len(src.splitlines())+1}:33: error: later typed return'])


def procedures():
    proof = 'sameAtom needs one proved owner'
    second = 'after must share the owner'
    direct = client.replace('forward(', 'readPair(')
    trial('direct', pair + direct, both, cost=True)
    trial('forward', pair + relay + client, both, cost=True)
    trial('weaker relay guarded', pair + relay.replace(shared, wide) +
          client.replace('sameAtom(b', 'equalIfShared(b'), both)
    rejected('weaker relay', pair + relay.replace(shared, wide) + client, 'sameAtom(b', proof)
    cross = client.replace('a.before, a.after', 'a.before, b.after')
    rejected('cross-use', pair + relay + cross, 'sameAtom(a', proof)
    trial('guard-use', pair + relay + cross.replace('sameAtom(a', 'equalIfShared(a'),
          '10 20 0 0 41 47 53 41 20 10 0 1 53 41 41 47')
    trial('static equality', pair + relay + fixed_owners(cross), both)
    trial('span', pair + span + wrapper, '10 20 0 41 41 20 10 0 53 47', cost=True)
    trial('shared actual span', pair + span + fixed_owners(wrapper.replace('equalIfShared', 'sameAtom')),
          '10 20 1 41 41 20 10 0 53 47')
    # A runtime guard can succeed for two hits without granting a static proof.
    with TemporaryDirectory(dir=work) as td:
        path = Path(td) / 'Span.inc'
        path.write_text(pair + span + wrapper)
        code = run(['bash',here/'run.sh',work,path,'--lower'],check=True,capture_output=True,text=True).stdout
        same = code.replace('demo(true,false)', 'demo(true,true)').replace('demo(false,true)', 'demo(false,false)')
        trial('both hits and both misses', same, '10 10 1 41 47 20 20 0 53 41', native=True)
    rejected('span-use', pair + span + wrapper.replace('equalIfShared', 'sameAtom'), 'sameAtom(a', proof)
    repeat = span.replace(wide, shared)
    rejected('unused span', pair + repeat, 'b.after ->', second)
    repaired = repeat.replace('b.after', 'a.after')
    trial('repair', pair + repaired + wrapper.replace('equalIfShared', 'sameAtom'), '10 20 1 41 47 20 10 0 53 41')
    rejected('weakened repair', pair.replace(shared, wide) + repaired, 'a.after ->', second)
    crossed = pair.replace('cached.after', 'tmp.after').replace('fresh.after', 'cached.after').replace('tmp.', 'fresh.')
    rejected('unused branch', crossed, 'fresh.after ->', second)
    for label, implementation, guarded in [('same', pair, both), ('changed', crossed, '10 20 0 0 41 41 53 47 20 10 0 0 53 47 41 41')]:
        weak = implementation.replace(shared, wide)
        rejected('lost ' + label, weak + direct, 'sameAtom(a', proof)
        rejected('forward ' + label, weak + relay, 'readPair(hit, cached', second)
        trial('guard ' + label, weak + direct.replace('sameAtom', 'equalIfShared'), guarded)
        trial('strong actuals ' + label, weak + fixed_owners(direct), guarded if label == 'same'
              else '10 20 1 0 41 41 53 47 20 10 0 1 53 47 41 41')
    trial('alias projection', pair + direct.replace('a.before, a.after', 'a.after, a.after'),
          '10 20 1 0 41 47 53 41 20 10 1 1 53 41 41 47')
    trial('guarded equal, unconditional miss', pair + relay + fixed_owners(cross.replace('sameAtom(a', 'equalIfShared(a')), both)
    renamed = pair.replace('owner N ', 'owner Z ').replace('Roots[N,N]', 'Roots[Z,Z]')
    trial('independent spelling', renamed + relay + client, both)
    rejected('same annotation is fresh twice', renamed + cross.replace('forward(', 'readPair('), 'sameAtom(a', proof)
    rejected('unknown owner', pair.replace('N,N]', 'N,Q]'), 'Q]', 'unbound result owner')
    trial('unused repaired', pair + repaired, '')
    trial('unused span', pair + span, '')


def written(left, right, common):
    exact = {k: f'Roots[{k[0]},{k[1]}]' for k in ('XX','XY','YX','YY')}
    types = dict(exact, shared=shared, independent=wide)
    leaf = dict(XX='cached', YY='fresh', XY='cross', YX='reverse', shared='fresh', independent='cross')
    lines = []
    for local, contract in [('cache', left), ('parse', right)]:
        lines.append(f'action {local}:[-> {types[contract]}] with Parsing in g = {leaf[contract]}Leaf;')
    names = []
    for local, adapted, offer in [('cache','left',left), ('parse','right',right)]:
        if offer != common:
            lines.append(f'action {adapted}:[-> {types[common]}] with Parsing in g = {local};')
            names.append(adapted)
        else:
            names.append(local)
    return '\n'.join(lines) + f'\naction read = {names[0]} <|> {names[1]};\nview a := read();\n'


def choices():
    assert written('XX','YY','shared') + 'val x <- sameAtom(a.before, a.after);\n' == ready
    trial('two edits', ready, single, cost=True)
    trial('one edit', written('XX','shared','shared') + 'val x <- sameAtom(a.before, a.after);\n', single, cost=True)
    common = written('shared','shared','shared').replace('freshLeaf', 'cachedLeaf', 1)
    trial('zero edits', common + 'val x <- sameAtom(a.before, a.after);\n', single, cost=True)
    versions = [ready, common, written('XX','shared','shared')]
    lowered = [execute([check], 'adaptation', input=v.split('val x')[0] +
                       'val x <- sameAtom(a.before, a.after);\n').stdout for v in versions]
    assert lowered[0] and len(set(lowered)) == 1
    trial('already split', written('XY','YX','independent') + 'val x <- equalIfShared(a.before, a.after);\n',
          '9 1 10 0 41 41 9 1 2 20 0 53 47')
    rejected('unproved common from crossed', written('XY','YX','shared'), 'cache;', 'after must share')
    trial('exact common', written('XX','XX','XX') + 'val x <- sameAtom(a.before, a.after);\n',
          '9 1 10 1 41 47 9 1 2 20 1 41 47', cost=True)
    rejected('unaligned', ready.split('action left')[0] + 'action read = cache <|> parse;\n',
             '<|>', 'choice requires a common written result')
    rejected('strengthen', written('independent','YY','shared'), 'cache;', 'after must share')
    twice = 'view b := read();\nval x <- sameAtom(a.before, b.after);\nval y <- sameAtom(b.before, b.after);\n'
    rejected('two choices', written('XX','YY','shared') + twice, 'sameAtom(a', 'sameAtom needs one')
    trial('two choices guarded', written('XX','YY','shared') + twice.replace('sameAtom(a', 'equalIfShared(a'),
          '9 1 10 1 2 20 0 0 41 47 53 41 9 1 2 20 1 10 0 1 53 41 41 47', cost=True)
    trial('two choices exact', written('XX','XX','XX') + twice,
          '9 1 10 1 2 20 1 1 41 47 41 47 9 1 2 20 1 10 1 1 41 47 41 47')
    # The oracle chooses the fixture's written annotation, never an inferred compiler fact.
    for left, right in product(contracts, repeat=2):
        possible = contracts[left] | contracts[right]
        common = left if left == right else 'shared' if possible <= {'XX','YY'} else 'independent'
        text = written(left,right,common)
        for cross in (False,True):
            query = twice if cross else 'val x <- sameAtom(a.before, a.after);\n'
            required = product(possible,repeat=2) if cross else zip(possible,possible)
            valid = all(x[0] == y[1] for x,y in required)
            result = execute([check], (left,right,cross), input=text+query)
            assert result.returncode == 0
            assert bool(result.stdout) == valid and (not result.stderr if valid else
                'sameAtom needs one' in result.stderr), (left,right,cross,result)
            counts['contracts', 'pass' if valid else 'stop'] += 1


def movement():
    with TemporaryDirectory(dir=work) as td:
        d = Path(td)
        src = d / 'Both.inc'
        src.write_text(pair + relay + client)
        generated = run(['bash', here/'run.sh',work,src,'--lower'],check=True,capture_output=True,text=True).stdout
        for width in (32,64):
            def adapt(line):
                if 'own region' in line:
                    return line.replace('make region {}', f'make region(128:UInt64 -> capacity_hint, {width}:UInt64 -> ptr_bits) {{}}')
                if line.startswith('proc run'):
                    return line.replace('const owner','owner')
                if '(c2.atom <-' in line:
                    return ('    const ref extra = make Growth(1048576:UInt64,3:UInt64) in X;\n'
                            '    const ref bytes = make Growth(1048576:UInt64,9:UInt64) in Y;\n' + line)
                return line
            text = 'array Growth[UInt64]:UInt64\n' + ''.join(map(adapt, generated.splitlines(True)))
            assert text.count('make Growth') == 8
            trial(f'move{width}', text, both, native=True)
            path = d / 'Move.cod'
            path.write_text(text)
            run([tool, path, d/'move.o'], check=True)
            run([root/'.deps/llvm/bin/clang', '-O1', '-DTRACE_MOVES', '-Wl,--wrap=mremap',
                 here.parent/'fixity-expressions/observe_move.c', d/'move.o',
                 root/'build/lib/libcod-runtime.a','-o',d/'go'], check=True)
            linked = run([d/'go'],capture_output=True,text=True,check=True)
            assert linked.stdout.split() == both.split() and linked.stderr.splitlines() == ['large move'] * 4, linked
            print(width,'four observed moves and both saved pairs')


if __name__ == '__main__':
    assert __debug__
    model()
    ordinary()
    procedures()
    choices()
    movement()
    print(counts)
    run(['size', check, tool], check=True)
