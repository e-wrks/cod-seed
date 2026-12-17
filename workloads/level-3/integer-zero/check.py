"""Compare the two #77 callers and other integer destinations in all three modes."""
from itertools import product
from pathlib import Path
import re
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
previous = here.parent / 'overload-literals'
tool = Path(sys.argv[1]).resolve()
baseline = sys.argv[2:] == ['--baseline']
assert baseline or len(sys.argv) == 2
modes = ('--check-declarations', '--emit-c-provider', '--run')
counts = dict.fromkeys(modes, 0)
io = 'using symbol "std:io" @print;\n'
ambiguous = 'ambiguous ordinary method selection'
outside = "integer literal is outside the selected scalar type's range"
no_default = 'literal does not fit an eligible numeric default'


def check(source, output=None, error=None, provider='', hosted_only=False, note=None):
    assert (output is None) != (error is None)
    (root / 'Base.cod').write_text(provider)
    path = root / 'Call.cod'
    path.write_text(source)
    for mode in modes:
        with tempfile.TemporaryDirectory() as dest:
            args = [tool, mode, path]
            if mode == '--emit-c-provider':
                args.append(dest)
            run = subprocess.run(args, capture_output=True, text=True, timeout=60)
            text = run.stderr.replace(str(root) + '/', '')
            reports = [line for line in text.splitlines() if ': error:' in line]
            if error and (not hosted_only or mode == '--run'):
                errors = [error] if isinstance(error, str) else error
                if mode == '--run':
                    errors = errors[:1]
                ok = (0 < run.returncode < 128 and not run.stdout and not list(Path(dest).iterdir())
                      and len(reports) == len(errors)
                      and all(re.match(r'(Base|Call)\.cod:\d+:\d+: error:', line) and reason in line
                              for line, reason in zip(reports, errors))
                      and (not note or text.count(note) == len(errors)))
                if len(errors) > 1:
                    ok = ok and run.returncode == 8 and 'diagnostic coverage incomplete' in text
            else:
                ok = run.returncode == 0 and not reports
                if mode == '--run':
                    ok = ok and run.stdout.split() == output.split()
                if mode == '--emit-c-provider':
                    ok = ok and all((Path(dest) / ('cod_providers.' + ext)).stat().st_size > 0
                                    for ext in ('c', 'h'))
            if not ok:
                raise SystemExit(f'{mode} expected {error or output} {note or ""} got {run.returncode}\n'
                                 f'{run.stdout}{text}\nBase.cod\n{provider}\nCall.cod\n{source}')
            counts[mode] += 1


def order(text, start, reverse):
    lines = text.splitlines(keepends=True)
    if reverse:
        lines[start], lines[start + 1] = lines[start + 1], lines[start]
    return ''.join(lines)


def family():
    provider = (previous / 'Base.cod').read_text().replace('n:UInt8', 'n:Int64')
    caller = (previous / 'Call.cod').read_text()
    # Vary one demand. Keep the other at a typed UInt64 throughout.
    operands = [('0', None), ('-0', '32' if baseline else None), ('-1', '32'),
                ('-0:UInt64', '71'), ('-0:Int64', '32'), ('(-0)', '32' if baseline else None),
                ('(-0) -> n', '32' if baseline else None), ('-1 -> n', '32'), ('0 -> n', None)]
    for reverse, site, (operand, marker) in product((False, True), ('internal', 'original', 'route'), operands):
        defining = site == 'internal'
        base = order(provider, 1, reverse)
        if defining:
            base = base.replace('route(1:UInt64)', f'route({operand})')
        actual = '1:UInt64' if defining else operand
        use = caller.replace('original(1)', f'original({actual})')
        if site == 'route':
            use = use.replace('route as original', 'route').replace('original(', 'route(')
        if baseline and operand == '-0:UInt64':
            check(use, error=outside, provider=base)
        elif marker is None:
            location = 'Base.cod:6:43' if defining else 'Call.cod:5:15'
            note = 'call family original resolves to Base.cod::route' if site == 'original' else None
            check(use, error=f'{location}: error: {ambiguous}', provider=base, note=note)
        else:
            check(use, f'{marker} 71' if defining else f'71 {marker}', provider=base)
    second = (previous / 'second.inc').read_text()
    for first, last in (('0', '-0'), ('-0', '0'), ('-0', '-0')):
        use = caller.replace('original(1)', f'original({first})') + second.replace('original(1)', f'original({last})')
        errors = [f'Call.cod:{line}:15: error: {ambiguous}' for line, operand in ((5, first), (7, last))
                  if not baseline or operand == '0']
        if errors:
            check(use, error=errors, provider=provider, note='call family original resolves to Base.cod::route')
        else:
            check(use, '71 32 32', provider=provider)
    # Separating the sign or applying it to a group is a different expression.
    for operand in ('- 0', '-(0)'):
        check(caller.replace('original(1)', f'original({operand})'),
              error='Call.cod:5:24: error: operand checking failed (code 2)', provider=provider)


def standalone():
    template = (here / 'Mark.cod').read_text()
    for reverse, signed_first in product((False, True), repeat=2):
        program = order(template, 2, reverse)
        if signed_first:
            program = program.replace('UInt8, Int64;', 'Int64, UInt8;')
        unsigned = ('8', '64' if baseline else '8', '64', '64', '8', '64')
        for value, marker in zip(('0', '-0', '-1', '-0:Int64', '255', '256'), unsigned):
            check(program.replace('<- -0;', f'<- {value};'), '64' if signed_first else marker)
    for x in ('0', '-0', '-1'):
        prefix = 'default UInt8;\n' + io
        local = prefix + f'func amount() -> UInt64 {{ val n <- {x}; return n }}\nbehave @print(amount());'
        module = prefix + f'val n <- {x};\nbehave @print(n:UInt64);'
        if x == '-1' or (baseline and x == '-0'):
            check(local, error=no_default)
            check(module, error=no_default, hosted_only=True)
        else:
            check(local, '0')
            check(module, '0')


def destinations():
    for x in ('0', '-0', '-1'):
        def unsigned(source, value='0', diagnostic=outside, provider=''):
            source = ('using "./Base.cod" amount\n' if provider else '') + io + source
            if x == '-1' or (baseline and x == '-0'):
                check(source, error=diagnostic, provider=provider)
            else:
                check(source, value, provider=provider)

        for kind in ('UInt8', 'UInt32', 'UInt64'):
            for body in (f'return {x}', f'return {x}:{kind}', f'val n:{kind} <- {x}; return n',
                         f'val n:{kind} <- 7; n <- {x}; return n'):
                unsigned(f'func amount() -> {kind} {{ {body} }}\nbehave @print(amount():UInt64);')
        for expr in (f'7:UInt8 + {x}', f'{x} + 7:UInt8', f'7:UInt8 + ({x})', f'7:UInt8 - {x}'):
            unsigned(f'func amount() -> UInt64 {{ return {expr} }}\nbehave @print(amount());',
                     '7', 'code 10')
        for expr in (f'0:UInt8 == {x}', f'{x} == 0:UInt8'):
            check(io + f'func amount() -> UInt64 {{ return if ({expr}) {{ 41:UInt64 }} else {{ 1:UInt64 }} }}\n'
                  'behave @print(amount());', '1' if x == '-1' else '41')
        arithmetic = ('default UInt8;\n' + io + f'func amount() -> UInt64 {{ return 7 + {x} }}\n'
                      'behave @print(amount());')
        if x == '-1' or (baseline and x == '-0'):
            check(arithmetic, error=no_default)
        else:
            check(arithmetic, '7')
        unsigned(f'func amount() -> UInt64 {{ return case 0:UInt8 of {{ {x} -> 41:UInt64; _ -> 2:UInt64 }} }}\n'
                 'behave @print(amount());', '41')
        unsigned('func amount(a:const array[UInt8,UInt32] in O) -> UInt64 where [const owner O] '
                 f'{{ return a[0:UInt32] }}\nbehave @print(amount([{x},1]));', diagnostic='code 2')
        array = f'func amount(row:I) -> const array[UInt8,I] in static where [I] {{ return [{x},1] }}'
        read = '\nconst ref a = amount(0:UInt32);\nbehave @print(a[0:UInt32]:UInt64);'
        missing = "could not prove the generic method's field operations"
        unsigned(array + read, diagnostic=missing)
        unsigned(read, diagnostic=missing, provider='export ' + array)
        enum = (io + 'enum Code:UInt8 { Zero = 0, One = 1 }\n'
                f'func amount() -> Code {{ return {x}:Code }}\nbehave @print((amount():UInt8):UInt64);')
        if x == '-1':
            check(enum, error='no such member of the asserted enum type')
        else:
            check(enum, '0')
    check(io + 'func amount() -> UInt64 { return (-0:Int64):UInt64 }\nbehave @print(amount());', '0')


def bounds():
    for width in (8, 32, 64):
        kind = f'Int{width}'
        limit = 1 << (width - 1)
        for n in (-limit-1, -limit, limit-1, limit):
            method = io + f'func amount() -> {kind} {{ return {n}:{kind} }}\n'
            observe = f'behave @print(if (amount() == {n}:{kind}) {{ 41:UInt64 }} else {{ 1:UInt64 }});'
            if -limit <= n < limit:
                check(method + observe, '41')
            else:
                check(method + 'amount():void;', error=outside)
    check(io + 'func amount() -> UInt64 { return 18446744073709551615 }\nbehave @print(amount());',
          '18446744073709551615')
    peer = (io + 'func amount() -> UInt64 { return if (1.0:Float64 / -0 < 0.0:Float64) '
            '{ 41:UInt64 } else { 1:UInt64 } }\nbehave @print(amount());')
    if baseline:
        check(peer, error='code 2')
    else:
        check(peer, '41')
    for value, sign in (('-0.0:Float64', '1'), ('-0:Float64', '1'), ('0:Float64', '0'),
                        ('(-0:Int64):Float64', '0')):
        check(io + 'func negative(v:Float64) -> bool { return (1.0:Float64 / v) < 0.0:Float64 }\n'
              f'behave @print(if (negative({value})) {{ 1:UInt64 }} else {{ 0:UInt64 }});', sign)


with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    family()
    standalone()
    destinations()
    bounds()
print('baseline' if baseline else 'trial', counts)
