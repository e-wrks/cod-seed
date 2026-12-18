"""Real client edits and alternate library roots. No policy selection in the emitter."""
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
from subprocess import run
import shutil

import model

here = Path(__file__).resolve().parent
reader = (here / 'Reader.cod').read_text()
later = '\nfunc later() -> UInt64 { return (2:Int64) }\n'
body = 'twice(flag,read_r,as_bit)'
driver = '    trial(result,114,0,false);'


def edit(src, old, new):
    assert src.count(old) == 1, old
    return src.replace(old, new)


def alternate_library(work, stage, name, binding, boundary):
    """Copy private sources, leaving each other interpretation intact."""
    src = work / stage / 'clients'
    dest = work / name
    if not dest.exists():
        shutil.copytree(src, dest, symlinks=True, ignore=shutil.ignore_patterns('bin', 'logs'))
        (dest / 'bin').mkdir()
        (dest / 'bin/clang').symlink_to(src / 'bin/clang')
        (dest / 'bin/cod-booter').hardlink_to(src / 'bin/cod-booter')
    pcl = dest / 'lib/cod/pcl'
    (pcl / 'Alternative.cod').write_text(binding)
    (pcl / 'Boundary.cod').write_text(boundary)
    return dest


def profiles(work):
    roots = {}
    for stage in ('base', 'test'):
        host = work / stage / 'clients'
        pcl = host / 'lib/cod/pcl'
        binding = (pcl / 'Alternative.cod').read_text()
        boundary = (pcl / 'Boundary.cod').read_text()
        standard = (work / stage / 'booter/library/pcl/Boundary.cod').read_text()
        ordinary = binding.split('using "./Boundary.cod" advance;')[0] + (host / 'Policy.cod').read_text().split(
            'export type Parsing;')[1]
        roots[stage] = host
        roots[stage + 'Raw'] = alternate_library(work, stage, stage + 'Raw', ordinary, standard)
    # Cross only the composition body. Keep scalar leaf edits separate.
    def variant(name, source=binding, policy=boundary):
        roots[name] = alternate_library(work, 'test', name, source, policy)
    variant('unconditional', ordinary)
    prior = boundary.split('export proc advance')[0]
    variant('scalar', policy=prior.replace('    propagate()\n', '') + (here / 'Scalar.inc').read_text())
    variant('trace', policy='using symbol "std:io" @print;\n' + edit(
        boundary, '    guard(() => {{ first() }}):void;', '    behave @print(77:UInt64);\n    guard(() => {{ first() }}):void;'))
    for tag, commands in [('early', 'next(); first()'), ('late', 'first()')]:
        variant(tag, policy=prior + 'export proc advance(here first() -> void, here next() -> void) -> void { ' + commands + ' }\n')
    for tag, before, after in [('field', 'self.next(case', 'self.first(case'),
                               ('cross', '(saved <- a)', '(answer <- a)'),
                               ('read', 'case saved', 'case answer')]:
        variant(tag, edit(binding, before, after))
    start, rest = binding.split('data Bound')
    variant('type', start + 'data Bound' + rest.replace('Delivery[A]', 'Delivery[B]'))
    # Compare a named factory with the same body selected via a
    # test-only knowhow. Keep the real Monad and Alternative intact.
    rewind = boundary.replace('ordered_choice,', 'attempt, ordered_choice,') + (here / 'Rewind.inc').read_text()
    step = (here / 'Bind.inc').read_text().replace('advance', 'rewound').replace('Bound[', 'Bracket[')
    step = step.replace('(>>=)', 'wrapped')
    head = 'export knowhow Monad[Parsing] {'
    variant('free', binding + step.replace(head, '').rstrip()[:-1], rewind)
    variant('scope', 'import "./Scope.cod" Scope;\n' + binding + step.replace(head,'export knowhow Scope[Parsing] {'), rewind)
    shutil.copy(here / 'Scope.cod', roots['scope'] / 'lib/cod/pcl')
    return roots


def scalar_leaves():
    src = reader
    for token, replacement in [('b', 'return CALL'), ('a', 'CALL:void'), ('r', 'if (!CALL) return 0:UInt64')]:
        call = f'expect_chunk(@live.run,@live.bytes,@live.issue,"{token}")'
        reject = 'if (!' + call + ') { behave @reject() }'
        src = edit(src, reject + ('; return true' if token == 'b' else ''), replacement.replace('CALL', call))
    return src


def legacy():
    src = scalar_leaves().replace('using symbol "pcl/Boundary.cod" @reject;\n', '')
    return src[:src.index('    effect @reject')] + src[src.index('    if (selected())'):]


def suffix():
    src = reader.replace('using "monad" (<|>);', 'using "monad" { (<|>), (>>=) };')
    src = src.replace('proc report(', (here / 'End.inc').read_text() + 'proc report(')
    return edit(src, '    action result = changed', '''    action after:[bool -> bool] with Parsing in g = make End in g { yes <- true };
    action entire = changed >>= after;
    action result = entire''')


def rewound(*, require_y=True, free=False):
    src = edit(suffix(), 'changed >>= after', 'wrapped(changed,after)')
    if free:
        src = edit(src, 'Alternative, Parsing', 'Alternative, Parsing, wrapped')
    else:
        src = edit(src, 'Alternative, Parsing', 'Alternative, Parsing, Scope')
        src = edit(src, 'using "monad"', 'using "pcl/Scope.cod" wrapped;\nusing "monad"')
    if not require_y:
        src = edit(src, '    mark(70:UInt64);\n    if (!expect_chunk(@live.run,@live.bytes,@live.issue,"y")) { behave @reject() };',
                   '    succeed(@live.run);').replace('requireY', 'passBit')
    return schedule(src)


def schedule(src, wrapper=False):
    first = src[:src.index(driver)]
    if wrapper:
        first = edit(first, 'fresh_run, continue_with', 'fresh_run, ordered_choice, continue_with')
        first = edit(first, 'proc trial(action selected:[-> bool] with Parsing in G,',
                     (here / 'Decorate.inc').read_text() + 'proc trial(action changed:[-> bool] with Parsing in G,'
                     'action fallback:[-> bool] with Parsing in G,suffix:bool,rewind:bool,')
        first = edit(first, 'receive(selected,result)', 'decorated(changed,fallback,result,suffix,rewind)')
    calls = []
    for text, empty, y, rewind in model.schedules():
        if not wrapper and (y or rewind):
            continue
        args = f'changed,fallback,{y},{rewind}' if wrapper else 'result'
        a = ord(text[0])
        b = ord(text[1]) if len(text) == 2 else 0
        calls.append(f'    trial({args},{a},{b},{empty})'.lower())
    return first + ';\n'.join(calls) + '\n}\nexercise();\n'


def focus():
    return reader[:reader.index(driver)] + '''    trial(changed,98,0,true);
    trial(changed,114,0,false);
    trial(changed,97,98,false)
}
exercise();
'''


def hints():
    probe = edit(focus(), '    if (!expect_chunk(@live.run,@live.bytes,@live.issue,"r"))',
                 '''    if (@live.empty) { succeed(@live.run); return 0:UInt64 };
    if (!expect_chunk(@live.run,@live.bytes,@live.issue,"r"))''')
    return edit(probe, '    if (result == 88) { report(p.issue) };', '''    if (result != 88) {
        continue_with(() => {{
            expect_chunk(@live.run,@live.bytes,@live.issue,"y"):void
        }},p.session,p.issue):void
    };
    report(p.issue);''')


def clients(root):
    ordinary = (root / 'TraceUse.cod').read_text()
    both = edit(reader, 'region Grammar {}', 'using "./Ordinary.cod" { Ordinary, Monad };\nregion Grammar {}')
    both += '\ndata Initial {' + ordinary.split('data Initial {')[1].replace(
        'Bit', 'Nonzero').replace('region Grammar {}', '').replace('exercise', 'ordinary')
    yield 'Both', both
    yield 'Alias', both.replace('Ordinary, Monad', 'Ordinary, Monad as Sequencing')
    yield 'NoOrdinary', both.replace('Ordinary, Monad', 'Ordinary') + later
    yield 'Reader', reader
    yield 'Cold', reader[:reader.index(driver)] + '}\nexercise();\n'
    yield 'Adapted', scalar_leaves()
    yield 'Direct', edit(reader.replace('using "./Twice.cod" twice;', 'using "monad" (>>=);'),
                         body, 'flag >>= read_r >>= as_bit')
    yield 'Ready', schedule(reader)
    yield 'Suffix', schedule(suffix())
    yield 'Wrapped', schedule(reader, True)
    yield 'AdaptedMatrix', schedule(scalar_leaves(), True)
    yield 'Focus', focus()
    yield 'Hints', hints()
    faults = run(['patch', '-s', '--fuzz=0', '-o', '-', here/'Reader.cod', here/'faults.diff'],
                 text=True, capture_output=True, check=True).stdout
    yield 'Faults', faults
    extra = 'proc later() -> UInt64 { throw Fault { n <- 3:UInt64 } }\n'
    yield 'DropFault', faults.replace('    catch (err:const Fault) { behave @print(100:UInt64 + err.n) }\n', '') + extra
    yield 'DropIntro', faults.replace(' catch (e:const Intro) { behave @print(200:UInt64 + e.n) }', '') + extra
    yield 'Missing', reader.replace('{ Monad, Alternative, Parsing }', '{ Alternative, Parsing }') + later
    yield 'Wrong', edit(reader, body, 'twice(flag,as_bit,read_r)') + later
    yield 'Second', edit(reader, body, 'twice(flag,read_r,read_r)') + later
    yield 'Unsupplied', reader.replace('    effect @reject = () => { return };', '')
    helper = (here / 'Choose.cod').read_text()
    (root/'Choose.cod').write_text(helper)
    (root/'Admit.cod').write_text(helper.replace('Monad', 'Alternative'))
    narrow = reader.replace('using "./Twice.cod" twice;', 'using "./Choose.cod" narrow;').replace(body, 'narrow(flag,want_a)')
    yield 'NoChoice', narrow + later
    yield 'Admitted', narrow.replace('Choose.cod', 'Admit.cod')


def borrowed():
    spec = spec_from_file_location('prior', here.parent / 'bind-lifetime/cases.py')
    prior = module_from_spec(spec)
    spec.loader.exec_module(prior)
    examples = dict(prior.sources())
    for name in ('mini', 'miniBind', 'miniScalarBind', 'full', 'concrete', 'miniOrdinary'):
        yield name, examples[name]
    for tag in ('Receiver', 'Scalar'):
        for atom in (8, 5):
            yield tag + str(atom), edit(examples[tag + 'Other'], 'past <- 8:UInt64', f'past <- {atom}:UInt64')
    for atom in (8, 5):
        src = prior.alternate(examples['full']).replace('make Tree in arena', 'make Tree in g')
        src = edit(src, 'Alternative.cod" Parsing;', 'Alternative.cod" { Parsing, Monad };')
        yield 'Spare' + str(atom), edit(src, 'past <- 8:UInt64', f'past <- {atom}:UInt64')
        yield 'Plain' + str(atom), edit(prior.alternate(prior.probe), 'past <- 8:UInt64', f'past <- {atom}:UInt64')
