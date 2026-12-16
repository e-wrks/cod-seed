"""Private compiler control. All clients are CoD. No expression selects a policy here."""
from pathlib import Path
import runpy
import shutil
import subprocess as sp
import sys
import tempfile

here = Path(__file__).resolve().parent
src = here / 'native'
compiler = Path(sys.argv[1]).resolve()
requested = set(sys.argv[2:])
prior = here.parent / 'action-receivers'
selected = set()
failed = []
wrong = 'operand checking failed (code 2)'
limit = 'action signatures and receiver call methods'


def call(args):
    return sp.run(args, cwd=w, capture_output=True, text=True)


def case(label, text, output='', error='', host_error=None):
    if requested and label not in requested:
        return
    selected.add(label)
    path = w / (label + '.cod')
    path.write_text(text)
    for mode in ['--check-declarations', '--emit-c-provider', '--run']:
        args = [tool, mode, path]
        if mode == '--emit-c-provider':
            args.append(w)
        result = call(args)
        problem = host_error if mode == '--run' and host_error else error
        if problem:
            good = result.returncode in (1, 2, 6, 8) and problem in result.stderr
        else:
            good = result.returncode == 0 and result.stdout.split() == (output.split() if mode == '--run' else [])
        if not good:
            print(label, mode, result.returncode, result.stdout, result.stderr[:350], flush=True)
            failed.append(label)
            return
    print(label, error or output or 'ok', host_error or '', flush=True)


def fixture(name):
    return (src / (name + '.cod')).read_text()


def controls():
    module = w / 'lib/cod/monad/__modu__.cod'
    head = fixture('Monad')
    for name, body, message in [
        ('Basic', head + fixture('Basic'), 'this module declaration is outside'),
        ('Required', head, 'name binding failed'),
        ('NoReceiver', head.replace(' on P', ''), limit),
        ('Fixed', head.replace(' on P','').replace('Monad[P,A,B]', 'Monad[P]')
                      .replace('[-> A]', '[-> bool]').replace('[A -> B]', '[bool -> bool]')
                      .replace('[-> B]', '[-> bool]'), limit)]:
        module.write_text(body)
        case(name, fixture('Generic'), error=message)
    module.write_text('export knowhow Relay[P] { export proc call(action x:[-> bool] in G) -> bool where [const owner G] }\n')
    case('Tiny', 'using "monad" Relay\n', error=limit)
    module.write_text('export type Ordinary;\n')
    case('TypedRelay', '''using "monad" Ordinary
export proc keep(action x:[-> bool] on P in G) -> action[-> bool] on P in G
    where [P, const owner G] { return x }
''', error='name binding failed')


def methods(reverse=False):
    args = [sys.executable, src / 'materialize.py', w]
    if reverse:
        args.append('--reverse')
    sp.run(args, check=True)
    return (w / 'Use.cod').read_text()


def co_d():
    for name in ['Policy', 'Producer', 'Facade']:
        shutil.copy(src / (name + '.cod'), w)
    use = methods()
    trace = '10 20 30 10 10 20 20 30 10 10 30 10 20 30 10'
    case('Full', use, trace)
    case('Adapt', fixture('Adapt'), '10 20 10')
    case('Timing', fixture('Timing'), '1 51 2 52 10 41 3 53 33 0 1 51 3 53 33 0')
    stored = fixture('Storage')
    case('Stored', stored, '10 20 10 20')
    if 'Stored' in selected and 'Stored' not in failed:
        moved()
    case('Local', fixture('Chains'), '10 20 30 10 10 20 20 30 10')
    case('Annotated', use.replace('action held =', 'action held:[-> bool] from (@print) in g ='), trace)
    case('Reverse', methods(True), trace)
    methods()
    case('NoReexport', stored.replace('"monad" (<|>)', '"./Facade.cod" (<|>)'),
         error='operand checking failed (code 11)', host_error='this import interpretation is outside')
    start = use[:use.index('    action gates =')]
    def unused(line):
        return start + '    ' + line + '\n}\ncompare();\n'
    case('Mixed', unused('action bad = p <|> b'), error=wrong)
    case('Claim', unused('action wrong:[-> bool] on Gate from (@print) in g = a <|> b'), error=wrong)
    case('LocalRebind', unused('action sel = a <|> b; sel = b <|> c'), error='code 7)')
    case('OtherRebind', unused('action sel = a <|> b; sel = p <|> q'), error='code 7)')
    def slot(line):
        return unused(line).replace('region Grammar', '''data Slot[owner G] { action rule:[-> bool] on Reading from (@print) in G }
region Grammar''')
    case('BadField', slot('action gate = p <|> q; const ref slot = make Slot in g { rule = gate }'), error=wrong)
    case('BadWrite', slot('''action gate = p <|> q;
    action read = a <|> b;
    const ref slot = make Slot in g { rule = read };
    slot.rule = gate'''), error=wrong)
    prefix = use[:use.index('    action read_zero')]
    case('WrongValue', prefix + '    action bad = integer <|> c\n}\ncompare();', error=wrong)
    case('NoIntegerChoice', prefix + '    action x = gates >>= to_number; action bad = x <|> x\n}\ncompare();', error=wrong)
    # Two conformances are not an implementation of presentation conflict checking.
    for a, b in [('Gate','Reading'),('Reading','Gate')]:
        dual = (src / 'Dual.cod.in').read_text().replace('FIRST', a).replace('SECOND', b)
        case('MissedConflict'+a, dual.split('    action pair =')[0] + '}\ninspect();\n')
        case('ConflictTrace'+a, dual, '10 20 1' if a == 'Gate' else '10 0')
    producer = fixture('Producer').replace('Other[owner G] <: Reading', 'Other[owner G] <: Gate')
    (w/'BadProducer.cod').write_text(producer)
    case('BadDelivery', 'using "./BadProducer.cod" supply\n', error=wrong)
    (w/'Lost.cod').write_text(producer.replace(' on Reading from',' from'))
    case('ErasedMixed', 'using "./Lost.cod" supply\n')
    case('NoRepair', stored.replace('Producer.cod','Lost.cod'), error=wrong)
    case('NoAuthority', stored.replace('proc test(width:UInt64)', '''proc build(ref input:UInt64 in O)
    -> action[-> bool] on Reader from (@print) in O where [const owner O] {
    return load(true, input)
}
proc test(width:UInt64)'''), error='const owner cannot supply')
    case('TypedOnly', stored.replace('action old =','action old:[-> bool] from (@print) in g ='), '10 20 10 20')


def moved():
    def link(srcfile, extra):
        sp.run([tool, srcfile, 'client.o'], check=True, cwd=w)
        sp.run([tool.with_name('clang'), 'client.o', *extra,
                w / 'lib/libcod-runtime.a', '-o', 'client'], cwd=w, check=True)
        result = call([w/'client'])
        result.check_returncode()
        return result
    trace = link('Stored.cod', ['-Wl,--wrap=mremap', here.parent/'fixity-expressions/observe_move.c'])
    assert trace.stdout == "result region moved\n10\n20\n" * 2, trace
    root = here.parents[2]
    for width in [32,64]:
        program = fixture('Storage').split('test(32);')[0]
        program = '\n'.join(x for x in program.splitlines() if 'const ref grow =' not in x)
        (w/'Small.cod').write_text(program + f'\ntest({width});\n')
        sizes = link('Small.cod', ['-Wl,--wrap=cod_lang_graph_region_acquire,--wrap=cod_lang_region_release,--wrap=cod_lang_region_reserve',
                                  here.parent/'declarative/observe_storage.c', '-I'+str(root/'booter/shared'),
                                  '-I'+str(root/'booter/shared/include')])
        assert sizes.stdout.split() == ['10','20'], sizes
        requests = [line.split(',') for line in sizes.stderr.splitlines()]
        assert [(row[0],row[3],row[4]) for row in requests] == [
            ('N','2','120'), ('N','2','120'), ('G','7','113')], sizes.stderr
        assert requests[-1][1] == str(width)
        print('Storage', width, sizes.stderr.strip(), flush=True)


def grouping():
    body = (prior/'Grouping.cod').read_text()
    body = body.replace('data Step {', 'type Reading;\ndata Step <: Reading {')
    body = body.replace('data Choice[owner G] {', 'data Choice[owner G] <: Reading {')
    body = body.replace('bool] from', 'bool] on Reading from')
    prefix = body.split('proc p()')[0] + body[body.index('func only_token'):body.index('proc nested')]
    choice = body[body.index('data Choice'):body.index('region Rules')]
    case('Commit', prefix + fixture('Sequence') + choice + fixture('Commit'), '1020 102030')
    # Reuse the original independent assertions for reentry, hint m and
    # the four outcomes. Only one reader factory now covers all four pairs.
    cases = runpy.run_path(str(prior / 'trial/groups.py'))['groups']
    for label, program, trace in cases():
        if label in ('LeftInline', 'LeftTyped', 'RightInline', 'RightNamed', 'Both'):
            app = program[program.index('region Rules'):]
            app = app.replace('bool] from', 'bool] on Reading from')
            case(label, body[:body.index('region Rules')] + app, trace)


with tempfile.TemporaryDirectory() as temp:
    w = Path(temp)
    (w/'bin').mkdir()
    tool = w/'bin/cod-booter'
    shutil.copy(compiler, tool)
    tool.with_name('clang').symlink_to(compiler.with_name('clang'))
    lib = compiler.parent.parent / 'lib'
    (w/'lib/cod/monad').mkdir(parents=True)
    for f in lib.glob('*.a'):
        (w/'lib'/f.name).symlink_to(f)
    for f in (lib/'cod').iterdir():
        if f.name != 'monad':
            (w/'lib/cod'/f.name).symlink_to(f)
    controls()
    co_d()
    grouping()
    if failed or requested - selected:
        sys.exit('unexpected ' + str(failed) + ', unknown ' + str(requested-selected))
    print(len(selected), 'programs in three modes')
