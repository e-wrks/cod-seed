"""Observe both actual readers, the providers and linked executions in a staged build."""
from collections import Counter
from pathlib import Path
import argparse
import shutil
import subprocess
import tempfile

here = Path(__file__).resolve().parent
cli = argparse.ArgumentParser()
cli.add_argument('--previous', action='store_true', help='compare the same identity cases on the prior installation')
cli.add_argument('stage', type=Path)
cli.add_argument('booters', nargs='*', help='paths relative to the stage')
args = cli.parse_args()
stage = args.stage.resolve()
seed = stage / 'build/bin/cod-seed'
booters = args.booters or ['build/bin/cod-booter', 'build/checked/bin/cod-booter']
workloads = stage / 'workloads/level-2'
counts = Counter()
check = '--check-declarations'
provider = '--emit-c-provider'
run = '--run'


def observe(command, status=0, diagnostics=(), output=None):
    p = subprocess.run(command, cwd=tmp, capture_output=True, text=True)
    if (p.returncode != status or any(x not in p.stderr for x in diagnostics)
            or (output is not None and p.stdout.split() != output.split())):
        raise AssertionError((command, source.read_text(), status, diagnostics, output,
                              p.returncode, p.stdout, p.stderr))
    if len(command) == 1:
        counts['seed-linked'] += 1
    elif isinstance(command[1], str):
        counts[command[1]] += 1
    return p.stderr


def emit_and_run(expected=None, error=None):
    ir = tmp / 'driver.ll'
    command = [seed, '--translate', source, '--emit-llvm', ir]
    if error:
        observe(command, 2, ['seed translation limit: ' + error])
        return
    observe(command)
    binary = tmp / 'driver'
    observe([stage / '.deps/llvm/bin/clang', ir, stage / 'build/lib/libcod-runtime.a',
             '-o', binary])
    observe([binary], output=expected)


def checked(tool, mode, path, *, output=None, status=0, diagnostics=(), extra=()):
    with tempfile.TemporaryDirectory(dir=tmp) as d:
        command = [tool, mode, path]
        if mode == provider:
            command.append(d)
        errors = observe([*command, *extra], status, diagnostics, output)
        if mode == provider:
            files = {p.name for p in Path(d).iterdir() if p.stat().st_size}
            if status:
                assert not list(Path(d).iterdir()), command
            else:
                assert files == {'cod_providers.c', 'cod_providers.h'}, command
        return errors


def passes(tool, path, expected=None, extra=()):
    checked(tool, check, path)
    checked(tool, provider, path)
    if expected is not None:
        checked(tool, run, path, output=expected, extra=extra)


def parse(text):
    source.write_text(text)
    observe([seed, '--parse', source])


def value_calls(tool, text):
    mismatch = 'operand checking failed (code 2)'
    outside = 'integer literal is outside the selected scalar type'
    profile = 'generic call instantiation is outside the supported compiler profile'

    def reject(body, message):
        source.write_text(body)
        for mode in [check, provider, run]:
            checked(tool, mode, source, status=1, diagnostics=[':3:15: error: ' + message])

    for supplied in ['UInt64', 'UInt64 -> T']:
        call = text.replace('where [UInt64]', f'where [{supplied}]')
        for value, result in [('-0', '0'), ('18446744073709551615', '18446744073709551615')]:
            source.write_text(call.replace('(42)', f'({value})'))
            passes(tool, source, result)
        source.write_text(call.replace('val answer', 'val n <- 42:UInt64; val answer').replace('(42)', '(n)'))
        passes(tool, source, '42')
        source.write_text(call.replace('(42)', '(42:UInt8)'))
        passes(tool, source, '42')
        for value, reason in [('-1', outside), ('true', mismatch), ('42:Int64', mismatch)]:
            reject(call.replace('(42)', f'({value})'), reason)

    for clause in ['UInt64 -> U', 'UInt64, UInt64']:
        reject(text.replace('where [UInt64]', f'where [{clause}]'), 'operand checking failed (code 9)')
    reject(text.replace(' where [UInt64]', ''), profile)
    byte = text.replace('where [UInt64]', 'where [UInt8]')
    reject(byte.replace('(42)', '(255)'), profile)
    reject(byte.replace('(42)', '(256)'), outside)
    reject(text.replace('return x', 'return true'), "could not prove the generic method's field operations")

    # Observe the selected body and the two argument positions independently.
    source.write_text(text.replace('return x', 'return x + x'))
    passes(tool, source, '84')
    for name, result in [('x', '43'), ('y', '47')]:
        source.write_text(text.replace('x:T', 'x:T, y:T').replace('return x', 'return ' + name)
                          .replace('(42)', '(43, 47)'))
        passes(tool, source, result)

    # The call clause takes precedence even when the numeral exceeds the local default.
    source.write_text('default UInt8;\n' + text.replace('(42)', '(1024)'))
    passes(tool, source, '1024')
    source.write_text('default UInt64;\n' + text.replace(' where [UInt64]', ''))
    passes(tool, source, '42')


def callers(tool):
    for prefix in (['where '] if args.previous else ['forall ', '∀']):
        # The trusted translator still stops at an explicit call clause.
        text = (here / 'Identity.cod').read_text().replace('∀', prefix)
        sends = ['(42) where [UInt64]', '(42:UInt64) where [UInt64 -> T]', '(42:UInt64)']
        if not args.previous:
            sends += ['(42) where [UInt64 -> T]', '(42:UInt64) where [UInt64]']
        for send in sends:
            parse(text.replace('(42) where [UInt64]', send))
            if 'where' in send:
                emit_and_run(error='explicit generic call arguments')
            else:
                emit_and_run('42')
            if not args.previous:
                passes(tool, source, '42')
                continue
            if send.startswith('(42)'):
                for mode in [check, provider]:
                    checked(tool, mode, source, status=1,
                            diagnostics=[':2:15: error: operand checking failed (code 1)'])
            else:
                passes(tool, source)
            checked(tool, run, source, status=1,
                    diagnostics=[':3:15: error: generic call instantiation is outside'])

        if not args.previous:
            value_calls(tool, text)

        loan = (here / 'Loan.cod').read_text().replace('forall [', prefix + '[')
        for name in ['identity', 'forall']:
            for suffix in ['', ' where [here]', ' where [here -> O]']:
                parse(loan.replace('identity(n)', 'identity(n)' + suffix).replace('identity', name))
                passes(tool, source, '42')
                if not suffix:
                    emit_and_run('42')

        parse((here / 'Nested.cod').read_text().replace('∀', prefix))
        passes(tool, source)
        emit_and_run(error='seed needs a named lexical procedure with a fixed independent signature')
        checked(tool, run, source, status=2, diagnostics=[':3:5: error: native lowering failed (code 1)'])

        if args.previous:
            continue

        for typename, slots in [('Entry', 'K,V'), ('forall', 'V')]:
            use = f'{typename}[{slots}]'
            parse(f'data {use} {{ item:V }}\nfunc copy(x:{use}) -> {use} {prefix}[{slots}] {{ return x }}\n')
            passes(tool, source)

        parse(f'func forall(x:T) -> T {prefix}# bind T\n[T] {{ return x }}\n')
        passes(tool, source)
        parse(f'proc symbol @log(x:const UInt64 in O) -> void {prefix}[const owner O];\n')
        passes(tool, source)
        # No new declaration binding. This compiler stops at the applied requirement.
        parse('using "cod/operators" Eq;\nfunc same(x:UInt64) -> bool '
              + prefix + '[Eq[UInt64]] { return x == x }\n')
        for mode in [check, provider]:
            checked(tool, mode, source, status=1,
                    diagnostics=['generic type instantiation is outside the supported compiler profile'])

        # Read the same public heads, constraints, relations and symbol contracts.
        for case in ['knowhow/relations/Vendor', 'booter-cli/generator/GenericPairs',
                     'symbol-declarations/Private', 'call-clauses/Prices']:
            parse((workloads / (case + '.cod')).read_text().replace('forall[', prefix + '['))
            passes(tool, source, {'call-clauses/Prices': '41 71',
                                  'symbol-declarations/Private': '7 9 41'}.get(case))

    parse((here / 'Indexed.cod').read_text())
    passes(tool, source, '41')
    emit_and_run('41')
    if args.previous:
        return
    native = workloads.parent / 'level-1/handle-acquisition.cod'
    observe([seed, '--parse', native])
    passes(tool, native)
    checked(tool, run, workloads / 'booter-cli/CheckViewSyntax.cod', output='1 1 1 1')
    passes(tool, workloads / 'booter-cli/generator/GenericPairClient.cod', '41 41', ['--', 'a'])
    passes(tool, workloads / 'bin-keys/FirstSpelling.cod', '41 41')
    passes(tool, workloads / 'nominal-action-arguments/__main__.cod', '1 33 171080 34 171099 ' * 2)


def dictionary(tool):
    parse((here / 'Dictionary.cod').read_text())
    emit_and_run(error=('specialization requiring a selected knowhow operation' if args.previous
                        else "checking String against Hashable for 'K'"))
    passes(tool, source, '2')
    if args.previous:
        return
    # A copy of the driver resolves a private sibling library. Never edit a running stage.
    root = tmp / 'comparison'
    (root / 'bin').mkdir(parents=True)
    local = root / 'bin/cod-booter'
    shutil.copy2(tool, local)
    (root / 'bin/clang').symlink_to(stage / '.deps/llvm/bin/clang')
    shutil.copytree(stage / 'booter/library', root / 'lib/cod')
    for lib in (stage / 'build/lib').glob('*.a'):
        (root / 'lib' / lib.name).symlink_to(lib)
    path = root / 'lib/cod/containers/dict/__modu__.cod'
    body = path.read_text()
    signature = 'export const func dict[K,V].len() -> UInt64'
    pattern = signature + ' ∀[K,V]'
    assert body.count(pattern) == 1
    for before in [' ∀', ' forall ', ' ', '\n', ' # type arguments\n', ' where ']:
        path.write_text(body.replace(pattern, signature + before + '[K,V]'))
        read = [seed, '--parse', path]
        if before in [' ∀', ' forall ']:
            observe(read)
            passes(local, source, '2')
            continue
        if before == ' where ':
            message = "generic declarations use 'forall' or '∀'"
            observe(read, 2, [f'{path}:75:45: {message}'])
            expect = f'{path}:75:45: error: {message}'
        else:
            site = '76:1' if '\n' in before else '75:45'
            observe(read, 2, [f'{path}:{site}: type arguments require a nominal type name'])
            expect = f'{path}:75:38: error: a type application requires a generic product name'
        for mode in [check, provider, run]:
            checked(local, mode, source, status=1, diagnostics=[expect])


def errors(tool):
    declare = "generic declarations use 'forall' or '∀'"
    invoke = "explicit call arguments use 'where'"
    bracket = 'expected a nonempty bracketed list'
    # Change one actual declaration at a time. Require the written site even
    # where recovery resumes at a nested head and reports additional errors.
    for path, row, column, token in [
        (workloads / 'knowhow/relations/Vendor.cod', 5, 53, 'forall'),
        (workloads / 'knowhow/relations/Vendor.cod', 18, 47, 'forall'),
        (workloads / 'knowhow/relations/Vendor.cod', 22, 47, 'forall'),
        (workloads / 'knowhow/relations/Vendor.cod', 24, 9, 'forall'),
        (workloads / 'symbol-declarations/Private.cod', 4, 30, 'forall'),
        (workloads / 'booter-cli/generator/GenericPairs.cod', 3, 5, 'forall'),
        (workloads.parent / 'level-1/handle-acquisition.cod', 7, 71, 'forall'),
        (here / 'Nested.cod', 3, 46, '∀'),
        (stage / 'booter/library/containers/dict/__modu__.cod', 17, 35, '∀'),
    ]:
        lines = path.read_text().splitlines(keepends=True)
        assert lines[row - 1].index(token + '[') == column - 1
        lines[row - 1] = lines[row - 1].replace(token + '[', 'where [', 1)
        source.write_text(''.join(lines))
        site = f':{row}:{column}: '
        observe([seed, '--parse', source], 2, [site + declare])
        for mode in [check, provider, run]:
            checked(tool, mode, source, status=1, diagnostics=[site + 'error: ' + declare])

    cases = [
        ('func id(x:T) -> T where [T] { return x }', 19, declare),
        ('func id(x:T) [T] { return x }', 14, declare),
        ('func id(x:T) -> T forall [] { return x }', 27, bracket),
        ('func id(x:T) -> T ∀[] { return x }', 23, bracket),
        ('func id(x:T) -> T forall T { return x }', 26, bracket),
        ('func id(x:T) -> T ∀ {T} { return x }', 23, bracket),
        ('func id(x:T) -> T forall [T,] { return x }', 29, 'source read failed'),
        ('func id(x:T) -> T forall [T] ∀[U] { return x }', 30, 'source read failed'),
        ('func id(x:T) -> T ∀[T { return x }', 25, 'source read failed'),
        ('func id(x:T) -> T { return foo(x) forall [T] }', 35, invoke),
        ('func id(x:T) -> T { return foo(x) ∀[T] }', 35, invoke),
        ('func foo(x:T) -> T { return foo(x) where [T] ∀[T] }', 46, invoke),
        ('func foo() -> UInt64 { return 2:UInt64 ∀ 3:UInt64 }', 40, 'source read failed'),
    ]
    for line, col, message in cases:
        source.write_text(line + '\nfunc later() -> { return 3 }\n')
        first = f':1:{col}: error: {message}'
        later = ':2:17: error: source read failed (code 20)'
        seed_errors = [':1:', ':2:17: expected a lexical name']
        if message == invoke or 'where [T] { return' in line:
            seed_errors.append(f':1:{col}: {message}')
        observe([seed, '--parse', source], 2, seed_errors)
        for mode in [check, provider, run]:
            diag = checked(tool, mode, source, status=1, diagnostics=[first, later])
            assert diag.index(first) < diag.index(later) and diag.count(': error:') == 2
            if mode != run:
                limited = checked(tool, mode, source, status=8,
                                  diagnostics=[first, 'diagnostic limit 1 reached', 'coverage incomplete'],
                                  extra=['--max-diagnostics', '1'])
                assert later not in limited and limited.count(': error:') == 1
                pair = checked(tool, mode, source, status=1, diagnostics=[first, later],
                               extra=['--max-diagnostics', '2'])
                assert pair == diag


for name in booters:
    counts.clear()
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        source = tmp / '__main__.cod'
        booter = stage / name
        callers(booter)
        dictionary(booter)
        if not args.previous:
            errors(booter)
        print(name, dict(counts))
