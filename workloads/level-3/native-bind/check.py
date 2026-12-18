"""Check the original source files first. Edits below are independent controls."""
from pathlib import Path
from subprocess import run
import sys

level = Path(__file__).resolve().parents[1]
root = level.parents[1]
tool, work = map(Path, sys.argv[1:])
mixed = level / 'bind-passability'
decisions = level / 'two-formals'
checks = links = 0
later = '\nfunc later() -> UInt64 { return (2:Int64) }\n'


def one(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new)


def check(name, source, answer, *, trace=None, moves=0, error=None, relay=None):
    global checks, links
    folder = work / name
    folder.mkdir()
    if relay:
        (folder / 'Relay.cod').write_text('using "monad" { Monad, (>>=) }\n' + relay)
    if isinstance(source, Path):
        path = source
    else:
        path = folder / 'Client.cod'
        path.write_text(source)
    out = folder / 'provider'
    out.mkdir()
    for mode, args in [('check', ['--check-declarations', path]),
                       ('provider', ['--emit-c-provider', path, out]),
                       ('run', ['--run', path])]:
        if trace and mode == "run":
            continue  # External visit observer needs a linked object.
        result = run([tool, *args], capture_output=True, text=True, timeout=45)
        (folder / (mode + '.log')).write_text(result.stdout + result.stderr)
        checks += 1
        if error:
            assert result.returncode > 0 and not result.stdout, (name, mode, result)
            expected_errors = error[mode] if isinstance(error, dict) else error
            for expected in expected_errors:
                if mode == "run" and expected.endswith(":33: error:"):
                    continue  # Hosting may stop at the primary error.
                assert expected in result.stderr, (name, mode, expected, result.stderr)
            assert not list(out.iterdir()), (name, mode)
        else:
            assert result.returncode == 0, (name, mode, result.stderr)
            if mode == 'provider':
                for suffix in ('c', 'h'):
                    assert (out / ('cod_providers.' + suffix)).stat().st_size
            if mode == 'run':
                assert result.stdout.split() == answer.split(), (name, result.stdout)
    if trace is None and not moves:
        return
    obj = folder / 'client.o'
    run([tool, path, obj], check=True)
    code = run(['size', '-A', obj], text=True, capture_output=True, check=True)
    size = sum(int(row.split()[1]) for row in code.stdout.splitlines() if row.startswith('.text '))
    extra = ['-I', out, out / 'cod_providers.c', mixed / 'visit.c'] if trace else []
    exe = folder / 'client'
    run([root / '.deps/llvm/bin/clang', '-O1', '-DTRACE_MOVES', '-Wl,--wrap=mremap',
         '-Wl,--wrap=cod_lang_region_reserve', level / 'fixity-expressions/observe_move.c',
         level / 'action-invocation-and-dispatch/reserve.c', obj, *extra,
         root / 'build/lib/libcod-runtime.a', '-o', exe], check=True)
    result = run([exe], check=True, capture_output=True, text=True, timeout=30)
    rows = result.stderr.splitlines()
    entered = [int(row.split()[1]) for row in rows if row.startswith('visit ')]
    assert result.stdout.split() == answer.split(), (name, result)
    assert entered == list(trace or ()) and rows.count('large move') == moves, (name, result)
    (folder / 'linked').write_text(result.stdout + result.stderr)
    links += 1
    print(name, '.text', size, 'moves', moves, 'entries', entered, rows[-1], flush=True)


def bad(name, text, site, reason='', recover=True):
    issues = [site + " error:"]
    if reason:
        issues.append(reason)
    if recover:
        text += later
        issues.append(f'{len(text.splitlines())}:33: error:')
    check(name, text, None, error=issues)


def grow(text, width, before):
    text = one(text, 'region Arena', 'array Growth[UInt64]:UInt8\nregion Arena')
    text = one(text, 'make region {}', f'make region(128:UInt64 -> capacity_hint,{width}:UInt64 -> ptr_bits) {{}}')
    return one(text, before, '    const ref block = make Growth(1048576:UInt64,7:UInt8) in g;\n' + before)


def instrument(text):
    text = one(text, 'region Arena', 'proc "C" mark(n:UInt64) -> UInt64;\nregion Arena')
    text = one(text, '    defer {', '    mark(10:UInt64):void;\n    defer {\n        mark(11:UInt64):void;')
    if 'data Inspect' in text:
        text = one(text, '    val tag', '    mark(20:UInt64):void;\n    val tag')
        text = one(text, '{ return value *', '{ mark(30:UInt64):void; return value *')
        end = next(line for line in text.splitlines() if 'action report =' in line)
    else:
        text = one(text, '{ return n +', '{ mark(20:UInt64):void; return n +')
        text = one(text, '    n <-', '    mark(30:UInt64):void;\n    n <-')
        end = ' = bump;'
    return one(text, end, end + '\n    mark(1:UInt64):void;')


def abort(text, call, line):
    failure = (mixed / 'Failure.cod').read_text()
    helper = failure[failure.index('using "std:exceptions"'):failure.index('region Arena')]
    text = one(text, 'region Arena', helper + 'region Arena')
    text = one(text, '):void\n    };', '):void;\n        interrupt()\n    };')
    return one(text, line, '''    val pending <- 41:UInt64;
    try {
        (pending <- ''' + call + '''):void
    } catch (bad:const UnhandledDeferError) { behave @print(91:UInt64) };
    behave @print(pending);''')


live = '50 50 49 1 50 49 49 0'
copied = '50 49 49 1 50 50 49 0'
decide = decisions / 'Decide.cod'
widths = level / 'bind-widening/WidthBind.cod'
loans = level / 'bind-loan/PickBind.cod'
for path, answer in [(mixed / 'Concrete.cod', '1150 750'), (mixed / 'Twice.cod', '1150 750'),
                     (decide, live), (widths, '42 141 400'), (loans, '50 49 49 50 50 49')]:
    check(path.stem, path, answer, trace=[])

calls = '    behave @print(report());\n    behave @print(report())'
for method in ('Concrete', 'Twice'):
    text = (mixed / (method + '.cod')).read_text()
    check(method + 'Cold', instrument(one(text, calls, '    behave @print(reader.saved)')), '1', trace=[1])
    check(method + 'Trace', instrument(text), '1150 750', trace=[1, 10, 11, 20, 30, 10, 11, 20, 30])
    check(method + 'Abort', instrument(abort(text, 'report()', calls)), '91 41', trace=[1, 10, 11])
    check(method + 'Other', one(text, 'self.chosen -> root', 'self.following -> root'), '120 750')
    held = one(text, calls, '''    view selected := x();
    behave @print(report());
    spare.past <- 9:UInt64;
    behave @print(h(k(selected)))''')
    for width in (32, 64):
        check(method + str(width), grow(text, width, calls), '1150 750', moves=1)
        check(method + 'Held' + str(width), grow(held, width, '    spare.past'), '750 1190', moves=1)

d = decide.read_text()
args = 'read,plus,change,pick.post'
invoke = 'decide(' + args + ')'
stmt = '    behave @print(' + invoke + ');'
ro = d.replace('-> ref UInt64', '-> ref const UInt64')
swapped = one(d, args, 'read,change,plus,pick.post')
values = one(ro, args, 'read,plus,plus,pick.post')
cancelled = abort(d, invoke, stmt)
for label, text, answer, first, second in [
        ('Delayed', d, live, 30, 20),
        ('Copied', one(d, 'write:const bool in G', 'write:bool'), copied, 20, 30),
        ('Swapped', swapped, copied, 20, 30),
        ('Readonly', values, '50 49 49 1 50 49 49 0', 20, 20)]:
    check(label, instrument(text), answer, trace=[1, 10, 11, first, 1, 10, 11, second])
check('Cancel', instrument(cancelled), '91 41 49 49 1 91 41 49 49 0', trace=[1, 10, 11] * 2)
check('TwoReceipts', one(d, '    if (write)', '    view again:A := x();\n    if (write)'), '50 49 49 0 50 50 49 1')
check('Redirect', one(d, '!self.post):void', '!self.post):void;\n        return self.current.value'),
      '50 49 50 1 50 49 49 0')
check('OtherBit', one(d, stmt, '    const ref other = make Pick in g { current = old; next = next; post <- write };\n'
                      + stmt.replace('pick.post','other.post')), copied)
for width in (32, 64):
    check('Decision' + str(width), grow(d, width, stmt), live, moves=2)

# A checked exit at any handoff must reach the caller with its own identity.
twice = (mixed / 'Twice.cod').read_text()
for tag, signature, slot, site, condition in [
        ('Producer', '() -> Hit[G]', 'x:[-> Hit[g]]', '    return { self.saved', 'self.saved == 1:UInt64'),
        ('Score', 'item:const Hit[G]) -> UInt64', 'k:[view const Hit[g] -> UInt64]', '    val tag', 'item.saved == 1:UInt64'),
        ('Scale', '(value:UInt64) -> UInt64', 'h:[UInt64 -> UInt64]', 'return value *', 'value == 115:UInt64')]:
    src = 'using "std:exceptions" Exception;\n' + one(twice, 'region Arena', 'data Fault <: Exception { n:UInt64 }\nregion Arena')
    src = one(src, signature, signature + ' throwing Fault')
    src = one(src, slot + ' with Ordinary', slot + ' with Ordinary throwing Fault')
    src = one(src, site, '    if (' + condition + ') { throw Fault { n <- 91:UInt64 } };\n    ' + site)
    bad(tag + 'Uncaught', src, '47:19:', 'caught or declared', recover=False)
    check(tag + 'Handler', one(src, calls, '''    try { behave @print(report()) }
    catch (bad:const Fault) { behave @print(bad.n) }'''), '91')

fee = one(twice, 'region Arena', 'val symbol @price:UInt64;\nregion Arena')
fee = one(fee, 'return tag', 'return @price + tag')
check('Discharged', one(fee, '    val tag', '    effect @price <- 2:UInt64;\n    val tag'), '1170 770')
bad('Ambient', one(fee, '    action x:[-> Hit[g]]', '    effect @price <- 5:UInt64;\n    action x:[-> Hit[g]]'),
    '42:5:', 'outside the declared cap', recover=False)

check('Explicit', one(twice, 'twice(x,k,h)', 'twice(x,k,h) where [g -> G, UInt64 -> B]'), '1150 750')
check('ExplicitFixed', one((mixed / 'Concrete.cod').read_text(),
      'scoreAndScale(x,k,h)', 'scoreAndScale(x,k,h) where [g -> G]'), '1150 750')
check('ExplicitDecision', one(d, invoke, invoke + ' where [g -> G]'), live)
check('TwoShapes', one(d, '    behave @print(old.value);',
      '    behave @print(decide(read,change,plus,pick.post));\n    behave @print(old.value);'),
      '50 50 50 50 0 50 50 49 49 1')
check('ConcreteDecision', decisions / 'Concrete.cod', live, trace=[])
check('OrdinaryDecision', (decisions / 'Decision.cod').read_text().replace(' where [const',' ∀[const'), live, trace=[])
check('OrdinaryScore', (mixed / 'Direct.cod').read_text().replace(' where [',' ∀['), '1150 750', trace=[])

cold = one(twice, calls, '    behave @print(reader.saved)')
bad('Untaken', one(ro, 'exercise(false);', ''), '41:36:', 'code 7')
other = one(d, '    const ref old', '    own region e:Arena <- make region {};\n    const ref old')
other = one(other, 'make Increment in g', 'make Increment in e')
other = one(other, 'change:[ref UInt64 in g -> UInt64] with Ordinary in g',
            'change:[ref UInt64 in e -> UInt64] with Ordinary in e')
bad('SplitDecision', other, '42:36:', 'code 6')
bad('WrongFormal', one(d, 'return f(saved)', 'return f(2:UInt64)'), '29:12:', 'code 2', recover=False)
bad('CrossedFirst', one(cold, 'A -> P', 'B -> P'), '43:21:', 'code 2')
bad('CrossedSecond', one(cold, 'B -> Q', 'A -> Q'), '43:21:', 'code 2')
bad('Private', one(cold, 'P -> B', 'Q -> B'), '27:34:', recover=False)
other = one(cold, 'data Reader', 'view Other[owner N] { val saved:UInt64, const ref root:const Tree in N, }\ndata Reader')
other = one(other, 'item:const Hit[', 'item:const Other[')
bad('Nominal', one(other, 'view const Hit[g]', 'view const Other[g]'), '44:21:', 'code 2')
other = one(cold, '    const ref scaler = make Scale in g', '    own region e:Arena <- make region {};\n    const ref scaler = make Scale in e')
bad('SplitScore', one(other, 'h:[UInt64 -> UInt64] with Ordinary in g',
                      'h:[UInt64 -> UInt64] with Ordinary in e'), '44:21:', 'code 6')
other = one(cold, '    action report', '    own region e:Arena <- make region {};\n    action report')
bad('WrongExplicit', one(other, 'twice(x,k,h)', 'twice(x,k,h) where [e -> G]'), '44:21:', 'code 6')

width = widths.read_text()
check('Wide', width.replace('41:UInt8', '255:UInt8').replace('300:UInt64', '4294967296:UInt64'),
      '256 355 4294967396')
for name, site, line in [('Before', '    action exact', 22), ('After', '    behave @print(exact', 25)]:
    bad('Narrow' + name, one(width, site, '    action bad = full >>= small;\n' + site),
        f'{line}:18:', 'code 2')
bad('Annotation', one(width, 'large:[UInt64', 'large:[UInt8'), '21:5:', recover=False)
pick = loans.read_text()
idle = pick[:pick.index('    if (write)')] + pick[pick.index('    behave @print(old.value)'):]
bad('UnusedWrite', idle.replace('-> ref UInt64', '-> ref const UInt64'), '31:21:', 'code 7')
for width in (32, 64):
    check('Pick' + str(width), grow(pick, width, '    if (write)'), '50 49 49 50 50 49', moves=2)

# Independent result dependencies. One shared example cannot justify a swap.
report = level / 'report-pair/Report.cod'
check('Report', report, '5213 5512 5618 5813')
bad('CrossedResult', one(report.read_text(), ' -> Parsed[S,N]', ' -> Parsed[N,S]'), '18:14:', 'code 5')

check('ShortBinder', twice.replace('∃[', '['), '1150 750')
check('ShortDecision', d.replace('∃[', '['), live)
check('Renamed', twice.replace('arg P', 'arg Arg').replace('A -> P', 'A -> Arg').replace('[P ->', '[Arg ->'), '1150 750')
bad('Opaque', one(d, 'return f(saved)', 'return saved'), '29:12:', 'code 10', recover=False)
bad('Separated', one(one(d, 'A -> Q', 'T -> Q'), 'view A,', 'view A, view T,'), '28:25:', 'code 2', recover=False)
bad('Undeclared', one(d, 'A -> Q', 'T -> Q'), '24:16:', recover=False)
bad('DuplicateOwner', one(cold, 'twice(x,k,h)', 'twice(x,k,h) where [g -> G,g -> G]'), '43:21:', 'code 9')
check('WrittenResult', one(twice, 'action report =', 'action report:[-> UInt64] with Ordinary in g ='), '1150 750')

numbers = one(twice, 'proc exercise()', '''data Number { n:UInt64 }
const proc Number.(())() -> UInt64 { return self.n }
proc exercise()''')
calc = '''    const ref start = make Number in g { n <- 2:UInt64 };
    action u:[-> UInt64] with Ordinary in g = start;
    action calc = twice(u,h,h);
    behave @print(calc());
'''
first = one(numbers, '    action report', calc + '    action report')
check('ScalarFirst', first, '200 1150 750')
check('ScalarLast', one(numbers, calls, calls + ';\n' + calc), '1150 750 200')
same = first[:first.index('    action report')] + '}\nexercise();\n'
bad('Coincident', one(same, 'B -> Q', 'A -> Q'), '47:19:', 'code 2')
wrong = one(d, '    const ref old', '    own region e:Arena <- make region {};\n    const ref old')
bad('OuterOwner', one(wrong, invoke, invoke + ' where [e -> G]'), '42:26:', 'code 6')
bad('UntakenSwapped', one(one(ro, 'exercise(true);', ''), args, 'read,change,plus,pick.post'),
    '41:31:', 'code 7')
check('Idle', cold, '1')

inner = one(pick, '    const ref old', '    own region e:Arena <- make region {};\n    const ref old')
inner = one(inner, 'make Increment in g', 'make Increment in e')
inner = one(inner, 'action change:[ref UInt64 in g -> UInt64] with Ordinary in g',
            'action change:[ref UInt64 in e -> UInt64] with Ordinary in e')
bad('SplitLoan', inner, '32:21:', 'code 6')
escape = one((mixed / 'Concrete.cod').read_text(), 'self.chosen -> root', 'temp -> root')
escape = one(escape, '    return { self.saved', '    const ref temp = make Tree { past <- 8:UInt64 };\n    return { self.saved')
bad('DeadTree', escape, '18:35:', 'code 5')
mutable = one(twice, 'item:const Hit[', 'item:Hit[')
bad('MutableView', one(mutable, 'view const Hit[g]', 'view Hit[g]'), '43:21:', 'code 2')
check('MissingProof', one(twice, ', Monad[M]', ''), None, error={
    'check': ['25:8: error: generic interface recipe'],
    'provider': ['25:8: error: generic interface recipe'],
    'run': ['43:21: error: generic call instantiation'],
})

# Move just the unchanged declaration across a module boundary. The owner
# label belongs to the published recipe even in the renamed use.
relay = twice[twice.index('export proc twice'):twice.index('proc exercise()')]
client = 'using "./Relay.cod" twice as chain\n' + one(twice, relay, '')
check('Imported', one(client, 'twice(x,k,h)', 'chain(x,k,h)'), '1150 750', relay=relay)
check('ImportedOwner', one(client, 'twice(x,k,h)', 'chain(x,k,h) where [g -> G]'), '1150 750', relay=relay)

# Prove which declarations the compiler consumes. Only edit the throwaway
# library made by verify.sh. Each case changes exactly one side.
lib = work / 'lib/cod/monad'
for name, file, before, after, site in [
        ('NonCap', 'Provider', 'export cap Ordinary;', 'export type Ordinary;', '10:8:'),
        ('BinderKind', 'Provider', 'view A, view B', 'A, view B', '11:18:'),
        ('Requirement', 'Core', 'A -> P', 'B -> P', '11:18:'),
        ('Implementation', 'Provider', 'A -> P] action k', 'B -> P] action k', '11:18:'),
        ('Stored', 'Provider', 'A -> P] action next', 'B -> P] action next', '43:21:'),
        ('OldMarker', 'Provider', '∃[arg P, A -> P] action next:[P', 'action next:[val const A', '43:21:')]:
    path = lib / (file + '.cod')
    original = path.read_text()
    try:
        path.write_text(one(original, before, after))
        bad(name, cold, site, recover=False)
    finally:
        path.write_text(original)

print(checks, 'driver checks,', links, 'linked observations')
