"""Invocation experiment. Run with the private booter from build.sh."""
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
            if not ok:
                raise SystemExit(f'{cmd} expected {fail or expected} [{r.returncode}] {r.stdout} {r.stderr}')
        counts[mode] += 1


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    shutil.copytree(here / 'invocation', root, dirs_exist_ok=True)

    def check(name, expected=None, fail=None):
        test(root / (name + '.cod'), expected, fail)

    def variant(name, *edits, expected=None, fail=None):
        text = (root / (name + '.cod')).read_text()
        for old, new in edits:
            assert old in text, (name, old)
            text = text.replace(old, new)
        (root / 'Edit.cod').write_text(text)
        check('Edit', expected, fail)

    for name in ('Inferred Linked Returned Typed TypedView Bool Fresh BoundWide Storage').split():
        check(name, '41')
    check('Parsed', '1')
    check('TypedLoan', '17')
    check('Delegate', '43')
    check('BoundSpan', '8')
    check('Active', '43')
    check('Pending', '41 1 41 41 1 41')
    check('Recursive', '23 41')
    for name in ('Late', 'FailCancel', 'FailReturnFault'):
        check(name, '90 99 41')
    check('Dynamic', '17 43 0')
    check('Repeat', '17 17 17 43 43 17 43 0')
    print('Invocation and retry', counts, flush=True)
    check('Depart', '90 99 41')
    variant('Depart', ('throwing Fault in g', 'in g'), fail='code 186')
    variant('Active', ('effect @mark <- 2:UInt64;', ''), fail='supply is unproved')
    variant('TypedView', ('Context[S,P,N] -> Parsed[S,N] where [const owner S,owner P,owner N]',
                          'Context[A,B,C] -> Parsed[A,C] where [owner C,const owner A,owner B]'),
            ('read(it)', 'read(it) where [n -> C,s -> A,p -> B]'), expected='41')
    variant('TypedView', ('view Context[S,P,N] -> Parsed[S,N]', 'view Context[S,P,N] -> Parsed[N,S]'), fail='code 2')
    variant('TypedView', ('type Parsing;', 'type Other; type Parsing;'),
            ('with Parsing in g', 'with Other in g'), fail='code 2')
    variant('TypedView', ('const ref root:Tree in N', 'const ref root:const Tree in N'), fail='code 7')
    variant('TypedView', ('read(it)', 'read(it) where [p -> N]'), fail='code 6')
    variant('TypedView', ('proc example()', 'data Retained[owner G] { val output:Parsed[G,G] }\nproc example()'),
            fail='lexical record')
    variant('TypedView', ('in s { next', 'in p { next'), expected='41')
    variant('TypedView', ('in s { next', 'in p { next'), ('    return { it.text',
            '    const ref copy = make Tree in S { next = null; atom <- it.root.atom; first <- it.root.first; past <- it.root.past };\n'
            '    return { it.text'), fail='const owner')
    variant('TypedLoan', ('    return it.root', '''    own region scratch:Arena <- make region {};
    const ref temporary = make Tree in scratch { next = null; atom <- 0:UInt64; first <- 0:UInt64; past <- 0:UInt64 };
    return temporary'''), fail='code 5')
    variant('TypedLoan', ('-> ref const Tree in N where [const owner S,owner P', '-> ref Tree in N where [const owner S,owner P'), fail='code 2')
    variant('Delegate', ('n2 -> N', 'arena -> N'), fail='code 6')
    variant('Delegate', ('in s2;', 'in p2;'), ('s2 -> S', 'p2 -> S'), expected='43')
    check('Twice', fail='code 5')
    variant('Twice', ('return run(p)', 'return attempt'), expected='17')
    print('Plus authority, delivery and replay', counts, flush=True)

    # Change only the route from the same written body to the caller.
    # A stored concrete receiver is a deliberately weaker control than
    # a field holding an arbitrary action. See limits/Store.cod.
    def through(text):
        return ('using "./WholeSig.cod" keep as forward;\n' +
                text.replace('    action read:', '    action original:')
                    .replace(' in g = parser;', ' in g = parser;\n    action read = forward(forward(original));')
                    .replace(' in g = receiver;', ' in g = receiver;\n    action read = forward(forward(original));'))

    matrix = dict(BoundSpan='8', BoundWide='41', TypedLoan='17', Fresh='41', Typed='41',
                  TypedView='41', Bool='41', FailCancel='90 99 41', Late='90 99 41',
                  FailReturnFault='90 99 41')
    for name, outcome in matrix.items():
        text = (root / (name + '.cod')).read_text()
        direct = re.sub(r'    action read:.*\n', '', text).replace('read(it)', 'parser(it)')
        plain = (direct.replace('parser(it)', 'read(it)').replace('proc (const Parse in G).(())', 'proc read')
                 .replace('const owner G, const owner S', 'const owner S').replace('self.step', '1:UInt64'))
        stored = (text.replace('proc example()', 'data Cell[owner G] { ref reader:Parse }\n'
                               'array Growth[UInt64]:UInt64\nproc example()')
                  .replace('    action read:', '    const ref cell = make Cell in g { reader = parser };\n    action read:')
                  .replace('in g = parser;', '''in g = cell.reader;
    cell.reader = make Parse in g { step <- 3:UInt64 };
    const ref more = make Growth(1048576:UInt64,7:UInt64) in g;'''))
        for route, code in [('Plain', plain), ('Direct', direct), ('Cell', stored), ('Twice', through(text))]:
            path = root / (route + name + '.cod')
            path.write_text(code)
            test(path, outcome)
    print('Plus procedure, direct, concrete slot and generic calls', counts, flush=True)
    for name in ('BadLoan', 'NoAlloc', 'StoreView'):
        test(here / 'limits' / (name + '.cod'), fail={
            'BadLoan':'code 5', 'NoAlloc':'const owner', 'StoreView':'lexical record'
        }[name])
    for name, evidence in [('Callable', 'supported checking profile'), ('Store', 'supported checking profile'),
                           ('Choice', 'operand checking|generic call'), ('Sig', 'SigLib.cod:1:'),
                           ('Pack', 'does not match|generic|operand checking'),
                           ('Parse', 'lexical record|code 5'), ('Ordinary', 'lexical record|code 5')]:
        test(here / 'limits' / (name + '.cod'), fail=evidence)
    local = here / 'limits/Explicit.cod'
    test(local, modes=modes[:2])
    test(local, fail='48:39:.*lowering', modes=modes[2:])
    print('Plus separate profile limits', counts, flush=True)
    for name, answer in [('Wrapper','43'), ('Survive','43'), ('Forward','43'), ('Moved','41 1 41 41 1 41'),
                         ('Saved','41'), ('Bridge','17 17 17 43 43 17 43 0 17 43 17 43 43 0 43 43')]:
        check(name, answer)
    for name, outcome in [('Depart','90 99 41'), ('Active','43'), ('Wrapper','43'), ('Recursive','23 41')]:
        (root / 'Edit.cod').write_text(through((root / (name + '.cod')).read_text()))
        check('Edit', outcome)
        if name == 'Active':
            variant('Edit', ('effect @mark <- 2:UInt64;', ''), fail='supply is unproved')
    for name, diagnostic in [('Payload','lexical record'), ('Escape','code 10'), ('Replace','code 2')]:
        test(here / 'limits' / (name + '.cod'),fail=diagnostic)
    variant('Forward', ('n2 -> N', 'arena -> N'), fail='code 6')
    helper = root / 'WholeSig.cod'
    contract = helper.read_text()
    helper.write_text(contract.replace('action[Sig] with M', 'action[M] with Sig'))
    check('Moved', fail='code 2')
    helper.write_text(contract.replace('return x', 'return x; return x'))
    check('Moved', fail='generic|profile|completed|unproved')
    print('Total including forwarded owner and helper edits', counts)
    helper.write_text(contract)
    check('Independent', '43')
    check('Mini', '41')
    variant('Mini', ('return a(c)', 'action result = a <|> a; return result(c)'), fail='19:21:.*code 2')
    variant('Mini', ('proc example()', 'data Slot[owner G] { action task:[view Context[N] -> UInt64 where [owner N]] with Parsing in G }\nproc example()'),
            ('return a(c)', 'const ref slot = make Slot in g { task = a }; return slot.task(c)'),
            fail='12:22:.*action signatures')
    print('Total including independent owners and reduced cases', counts)
