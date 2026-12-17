"""Run using the private booter prepared by build.sh."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
tool = Path(sys.argv[1]).resolve()
modes = ('--check-declarations', '--emit-c-provider', '--run')
counts = dict.fromkeys(modes, 0)


def test(path, expected='', fail=None, modes=modes):
    for mode in modes:
        cmd = [tool, mode, path]
        with tempfile.TemporaryDirectory() as out:
            if mode == '--emit-c-provider':
                cmd.append(out)
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
            if fail:
                ok = 0 < r.returncode < 128 and re.search(fail, r.stderr + r.stdout)
                if mode == '--emit-c-provider':
                    assert not list(Path(out).glob('*')), cmd
            else:
                ok = r.returncode == 0 and (mode != '--run' or r.stdout.split() == expected.split())
                if ok and mode == '--emit-c-provider':
                    for ext in ['c', 'h']:
                        assert (Path(out) / ('cod_providers.' + ext)).stat().st_size > 0, cmd
            if not ok:
                raise SystemExit(f'{cmd} expected {fail or expected} [{r.returncode}] {r.stdout} {r.stderr}')
        counts[mode] += 1


previous = here.parent / 'action-invocation-and-dispatch'
standard = here.parents[1] / 'level-2'


def edits(text, *changes):
    for old, new in changes:
        assert old in text, old
        text = text.replace(old, new)
    return text


def message(label):
    print(label, counts, flush=True)


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)

    def example(text, expected='', fail=None, commands=modes):
        path = root / 'Check.cod'
        path.write_text(text)
        test(path, expected, fail, commands)

    # A separate label map belongs to every candidate.
    fees = (here / 'Fees.cod').read_text()
    audit = (here / 'Audit.cod').read_text()
    move = (here / 'Move.cod').read_text()
    narrow, broad = re.split(r'(?<=\n)(?=export func)', fees)
    single = 'charge(x,z,1:UInt8)'
    mixed = 'charge(z -> b,x -> a,1:UInt8 -> tier)'
    trace = '1731 60 3143'
    bad = 'code [269]|does not match|wrong number'
    reverse = '\n'.join(audit.splitlines()[:9] + [
        '    behave @print(charge(x,y,1:UInt8));',
        '    behave @print(charge(z,y,1:UInt8));',
        '    behave @print(charge(x,z,1:UInt8))', '}', 'audit();', ''])
    later = audit.split('    behave')[0].replace('audit() -> void', 'audit() -> UInt64') + (
        '    return charge(x,z,1:UInt8)\n}\nfunc later() -> UInt64 { return (2:Int64) }\n')
    for local in (False, True):
        def caller(source, family):
            if local:
                return family.replace('export func fee', 'func charge') + source.split('\n', 1)[1]
            (root / 'Fees.cod').write_text(family)
            return source

        for swapped in (False, True):
            def pair(x, y):
                return y + x if swapped else x + y

            family = pair(narrow, broad)
            example(caller(audit, family), trace)
            example(caller(reverse, family), '60 3143 1731')
            example(caller(edits(audit, (single, mixed)), family), trace)
            example(caller(edits(audit, ('1:UInt8', '1:UInt64')), family), '1731 1743 3143')
            example(caller(edits(audit, ('1:UInt8', '1')), family), fail='ambiguous')
            example(caller(audit, edits(family, ('return a + b', 'val total <- a + b; return total'))), trace)
            for args in [single, mixed]:
                example(caller(edits(audit, (single, args + ' where [blue -> U,red -> L]')), family), trace)
                example(caller(edits(audit, (single, args + ' where [blue -> L,red -> U]')), family), fail=bad)
            example(caller(edits(audit, (single, single + ' where [blue,red]')),
                           edits(family, ('const owner L, const owner U', 'const owner U, const owner L'))), trace)
            example(caller(edits(audit, ('charge(x,y,1:UInt8)', 'charge(x,y,1:UInt8) where [red -> R]')), family), trace)
            # Narrow is otherwise better here. Even with the same actual
            # for both roles it has no L,U slots in its public signature.
            for send in ('x,y,1:UInt8', 'y -> b,x -> a,1:UInt8 -> tier'):
                explicit = 'charge(' + send + ') where [red -> L,red -> U]'
                example(caller(edits(audit, ('charge(x,y,1:UInt8)', explicit)), family), '1731 1743 3143')
            example(caller(move, pair(narrow.replace('a + b', 'a * 100:UInt64 + b'), broad.replace('100:', '10:'))),
                    '3141 3141 329 329')
        example(caller(move, narrow), fail='code 6')
        example(caller(later, narrow), fail=r'code 6[\s\S]*code 10[\s\S]*coverage incomplete', commands=modes[:2])
        example(caller(later, narrow), fail='code 6', commands=modes[2:])
        example(caller(later.replace('x,z', 'x,y'), narrow), fail='code 10')
        example(caller(audit.replace('1:UInt8', 'true'), fees), fail='code 2')
        # Overloads differing only by owner repetition stop before a call.
        example(caller(audit.replace(',1:UInt8', ''), re.sub(', tier:UInt(8|64)', '', fees)), fail='duplicate signature')
    message('Loans')

    typed = (previous / 'invocation/TypedView.cod').read_text()
    third = (here / 'Third.cod').read_text()
    after = (here / 'After.cod').read_text()
    pipeline = (here / 'Pipeline.cod').read_text()
    for src in (pipeline, third, after):
        example(src, '43')
    example(edits(third, ('answer.past == 1 && second.past', 'answer.past == 1 && second.first == 0 && second.past'),
                  ('    assert end.first == 1 && end.past == 2;', '''    assert end.first == 1 && end.past == 2;
    assert parsing.session.state.offset == 2 && p2.session.state.offset == 1;''')), '43')
    example(re.sub(r' where \[[^\n;]* -> [NPS]\]', '', third), '43')
    for stale in ('p2 -> P', 'arena -> P'):
        example(edits(third, ('parsing -> P', stale)), fail='code 6')
    example(edits(after, ('return read(it) where [S -> S, parsing -> P,N -> N]', '''
    const ref short = make Tree in parsing { next = null; first <- 0:UInt64; past <- 0:UInt64 };
    view tmp := context(source, parsing.session, parsing.issue, short);
    return read(tmp)''')), fail='code 10')
    example(typed, '41')
    private = 'const owner G, const owner S, owner P, owner N'
    public = 'view Context[S,P,N] -> Parsed[S,N]'
    alternative = 'view Context[U,V,W] -> Parsed[U,W]'
    example(edits(typed, (private, 'const owner N, const owner G,owner P,const owner S')), '41')
    for clause in ('[n,s,p]', '[s -> U,n -> W,p -> V]'):
        example(edits(typed, (public + ' where [const owner S,owner P,owner N]',
                              alternative + ' where [owner W,const owner U,owner V]'),
                      ('read(it)', 'read(it) where ' + clause)), '41')
    shared = edits(typed, ('in s {', 'in p {'), ('in n {', 'in p {'))
    example(shared, '41')
    for src in (typed, shared):
        example(edits(src, (public, 'view Context[S,P,N] -> Parsed[N,S]')), fail='code 2')
        example(edits(src, ('view it:Context[S,P,N]) -> Parsed[S,N] where [' + private,
                            'view it:Context[G,P,N]) -> Parsed[G,N] where [const owner G,owner P,owner N')),
                fail='code 2')
    example(edits(shared, ('Context[S,P,N]) -> Parsed[S,N] where [' + private,
                           'Context[S,P,P]) -> Parsed[S,P] where [const owner G,const owner S,owner P')), fail='code 2')
    example(edits(shared, ('-> Parsed[S,N] where [const owner G', '-> Parsed[N,S] where [const owner G')), fail='code 5')
    example(edits(typed, ('in s {', 'in g {'),
                  ('view it:Context[S,P,N]) -> Parsed[S,N] where [' + private,
                   'view it:Context[G,P,N]) -> Parsed[G,N] where [const owner G,owner P,owner N')), fail='code 2')
    for clause in ('[s -> S,s -> S]', '[p -> T]'):
        example(edits(typed, ('read(it)', 'read(it) where ' + clause)), fail='code 9')
    example(edits(typed, ('const ref root:Tree in N', 'const ref root:const Tree in N')), fail='code 7')
    example(edits(shared, ('    return { it.text', '''    const ref copy = make Tree in S {
        next = null; atom <- it.root.atom; first <- it.root.first; past <- it.root.past };
    return { it.text''')), fail='const owner cannot supply')
    example(edits(pipeline, ('owner Nodes]]', 'const owner Nodes]]')), '43')
    example(edits(pipeline, ('owner P,owner N]]', 'owner P,const owner N]]')), fail='code 2')
    example(edits(pipeline, (', const ref store:Tree in N', ''), (', ref store:Tree in N', ''),
                  (', store -> store', ''), ('pos,value,out', 'pos,value')), fail='code 2')
    example(edits(pipeline, ('    return it.root.atom + self.add', '''    const ref new = make Tree in N {
        next = null; atom <- 1:UInt64; first <- 0:UInt64; past <- 0:UInt64 };
    return it.root.atom + self.add''')), fail='const owner cannot supply')
    reordered = 'const owner G, const owner N, const owner S, owner P'
    ordered = 'const owner G, const owner S, owner P,const owner N'
    example(edits(pipeline, (reordered, ordered)), '43')
    example(edits(pipeline, (reordered, ordered), ('owner Nodes]]', 'const owner Nodes]]')), '43')
    allocate = '    const ref copy = make Tree in N { next = null; atom <- it.root.atom; first <- it.root.first; past <- it.root.past };'
    swapped = edits(pipeline, (private, ordered), (allocate + '\n    return copy', '    return it.root'),
                    (reordered, reordered.replace('const owner N', 'owner N')),
                    ('    return it.root.atom + self.add', allocate + '\n    return copy.atom + self.add'))
    example(swapped, '43')
    example(edits(swapped, ('owner Nodes]]', 'const owner Nodes]]')), fail='code 2')
    look = pipeline.index('    const ref look')
    value = pipeline.index('    const ref value')
    relay = pipeline[:pipeline.index('proc example()')] + '''
proc relay(view again:Result[A,B,C]) -> UInt64 where [const owner A,owner B,const owner C] {
    own region g:Arena <- make region {};
''' + pipeline[look:value] + '    return inspect(again)\n}\n' + pipeline[pipeline.index('proc example()'):look] + (
        pipeline[value:pipeline.index('    return inspect(again)')] + '    return relay(again)\n}\nbehave @print(example());\n')
    example(relay, fail='const owner cannot supply')
    example(edits(relay, ('owner B,const owner C', 'owner B,owner C')), '43')
    example(edits(relay, ('owner Nodes]]', 'const owner Nodes]]')), '43')
    example(edits((previous / 'invocation/Mini.cod').read_text(),
                  ('return a(c)', 'action either = a <|> a; return either(c)')), fail='code 2')
    test(previous / 'limits/TwoErrors.cod', fail='outside the supported compiler profile')
    for name in ['Depart', 'FailCancel', 'FailReturnFault', 'Late']:
        test(previous / ('invocation/' + name + '.cod'), '90 99 41')
    active = (previous / 'invocation/Active.cod').read_text()
    example(active, '43')
    example(edits(active, ('effect @mark <- 2:UInt64;', '')), fail='supply is unproved')
    test(standard / 'tail-transfer/SharedOwner.cod', '41 41')
    message('Plus scoped roles and independent controls')
    stale = edits(third, ('parsing -> P', 'p2 -> P')) + '\nfunc later() -> UInt64 { return (2:Int64) }\n'
    example(stale, fail=r'code 6[\s\S]*code 10[\s\S]*coverage incomplete', commands=modes[:2])
    example(stale, fail='code 6', commands=modes[2:])
    test(previous / 'limits/BadLoan.cod', fail='code 5')

    original = standard / 'knowhow'
    for name in ['Vocabulary', 'Dimensions', 'ParcelOrder', 'Aliased', 'SameOwner']:
        shutil.copy(original / (name + '.cod'), root)
    test(root / 'SameOwner.cod', fail='does not satisfy the required knowhow signature')
    relay = (here / 'Infer.cod').read_text()
    client = (here / 'Both.cod').read_text()
    flip = edits(client, ('print(check(', 'print(other('), ('print(joint(', 'print(check('), ('print(other(', 'print(joint('))
    facade = (original / 'Facade.cod').read_text()
    for provider in (facade, edits(facade, ('ParcelOrder', 'Aliased'), ('CrossComparable', 'Across'))):
        (root / 'Facade.cod').write_text(provider)
        for suffix in ('', ' where [U,V]', ' where [V -> R,U -> L]'):
            (root / 'Infer.cod').write_text(edits(relay, ('relation(a, b)', 'relation(a, b)' + suffix)))
            for body in (client, flip):
                example(body, '41 42 43 41 42 43')
        for clause, code in [('U -> S,V -> T', 9), ('U -> U,V -> V', 9), ('V,U', 6),
                             ('V -> L,U -> R', 6), ('U -> L,U -> R', 6)]:
            (root / 'Infer.cod').write_text(edits(relay, ('relation(a, b)', f'relation(a, b) where [{clause}]')))
            example(client, fail=rf'Infer.cod:5:.*code {code}')
    message('Plus selected requirements in both orders')
