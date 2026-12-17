"""Replay the 71c9984 inputs and verify selection before defaulting in the trial."""
from itertools import product
from pathlib import Path
import re
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
tool = Path(sys.argv[1]).resolve()
baseline = sys.argv[2:] == ['--baseline']
assert baseline or len(sys.argv) == 2
base = (here / 'Base.cod').read_text()
caller = (here / 'Call.cod').read_text()
second = (here / 'second.inc').read_text()
both = caller + second
modes = ('--check-declarations', '--emit-c-provider', '--run')
counts = dict.fromkeys(modes, 0)
ambiguous = 'ambiguous ordinary method selection'
label = 'no parameter with this label'


def edit(source, old, new):
    assert source.count(old) == 1, old
    return source.replace(old, new)


def in_body(provider, operand):
    return edit(provider, 'route(1:UInt64)', f'route({operand})')


def uses(first, last=None):
    def send(text, value):
        return edit(text, 'original(1)', f'original({value})')
    return send(caller, first) + (send(second, last) if last is not None else '')


def reverse(source):
    lines = source.splitlines(keepends=True)
    lines[1], lines[2] = lines[2], lines[1]
    return ''.join(lines)


def exchange(text):
    return text.replace('default UInt8;', 'default TEMP;').replace(
        'default UInt64;', 'default UInt8;').replace('default TEMP;', 'default UInt64;')


def plain(text):
    return edit(text, 'route as original', 'route').replace('original(', 'route(')


def standalone(source):
    for name in ('low', 'high'):
        source = source.replace('behave @print(original(1));',
                                f'val {name} <- 1;\nbehave @print(original({name}));', 1)
    return source


def run(tag, provider, client, output=None, errors=(), origin=None, cap=None):
    (root / 'Base.cod').write_text(provider)
    path = root / 'Call.cod'
    path.write_text(client)
    assert output is not None or errors
    assert baseline or (output is None) == bool(errors)
    for mode in modes:
        with tempfile.TemporaryDirectory() as dest:
            args = [tool] + ([] if cap is None else ['--max-diagnostics', str(cap)]) + [mode, path]
            if mode == modes[1]:
                args.append(dest)
            r = subprocess.run(args, capture_output=True, text=True, timeout=60)
            message = r.stderr.replace(str(root) + '/', '')
            reports = [line for line in message.splitlines() if ': error:' in line]
            # One prior extension stops only during declaration-only publication.
            if errors and (output is None or mode != '--run'):
                expected = errors[:1 if mode == '--run' else cap]
                ok = (0 < r.returncode < 128 and not r.stdout and not list(Path(dest).iterdir())
                      and len(expected) == len(reports)
                      and all(re.search(pattern, line) for pattern, line in zip(expected, reports)))
                if origin:
                    ok = ok and message.count(origin) == sum('code 10' not in error for error in expected)
                if mode != '--run' and len(expected) > 1:
                    ok = ok and r.returncode == 8 and (cap is not None or 'diagnostic coverage incomplete' in message)
            else:
                ok = r.returncode == 0 and not reports
                if mode == '--run':
                    ok = ok and r.stdout.split() == output.split()
                if mode == '--emit-c-provider':
                    ok = ok and all((Path(dest) / ('cod_providers.' + ext)).stat().st_size > 0 for ext in ('c', 'h'))
            if not ok:
                raise SystemExit(f'{tag} {mode} expected {output or errors} got {r.returncode}\n{r.stdout}{message}\n'
                                 f'Base.cod\n{provider}\nCall.cod\n{client}')
            counts[mode] += 1


def published_extension():
    provider = (here.parent / 'overload-selection/Base.cod').read_text()
    methods = (here.parent / 'overload-selection/Extended.cod').read_text().split('export func')[0]
    driver = (here.parent / 'overload-selection/Extension.cod').read_text()
    driver = edit(edit(driver, 'Extended.cod" extra', 'Extended.cod" route as extra'),
                  'original(1:UInt8)', 'original(1:UInt64)')
    for declaration in ('', 'func unused(k:UInt8) -> UInt64 { return 0:UInt64 }',
                        'func unused(ref k:UInt64 in S) -> UInt64 where [const owner S] { return k }'):
        (root / 'Extended.cod').write_text(methods + 'export route\n' + declaration + '\n')
        sparse = 'ref k' not in declaration
        run(('separate publication', declaration), provider, driver, '41 71',
            ['Call.cod:2:7:.*could not allocate dependency graph storage'] if baseline and sparse else ())


def prior():
    for same in (False, True):
        client = plain(caller) if same else caller
        run('initial', base, client, '71 32')
        run('wide', exchange(base), exchange(client), '71 71')
        run('none', base.split('\n', 1)[1], client.split('\n', 1)[1], errors=['Call.cod:4:15:.*code 2'])
        run('source', in_body(base, '1'), client.replace('(1)', '(1:UInt64)'), errors=['Base.cod:6:43:.*' + ambiguous])
    for value in ('0', '1'):
        run('both', base, uses(value, value), '71 32 71')
        run('swapped', base, exchange(uses(value, value)), '71 71 32')
    run('too early', base, uses('256', '256'), errors=['Call.cod:5:24:.*eligible numeric default'])
    run('binding', base, standalone(both), '71 32 71')
    run('typed', base, uses('1:UInt64', '1:UInt8'), '71 71 32')
    run('label', base, uses('1:UInt64 -> n'), errors=['Call.cod:5:24:.*named call argument'])
    run('source label', in_body(base, '1:UInt64 -> n'), uses('1:UInt64'), errors=['Base.cod:6:43:.*ordinary method family'])
    print('Prior observations', counts, flush=True)


def client_matrix():
    # Exchange the two directives in the client only. The provider is fixed.
    for value in ('1', '0'):
        run(('only client', value), base, exchange(uses(value, value)),
            errors=['Call.cod:5:15:.*' + ambiguous, 'Call.cod:7:15:.*' + ambiguous],
            origin='call family original resolves to Base.cod::route')
    run('only client wide', base, exchange(uses('256', '256')), '71 71 71')
    run('only client bindings', base, standalone(exchange(both)), '71 71 32')
    run('only client typed', base, exchange(uses('1:UInt64', '1:UInt8')), '71 71 32')
    for flip, rename, swapped in product((False, True), repeat=3):
        provider = reverse(base) if flip else base
        names = (lambda text: text) if rename else plain
        client = (lambda text: names(exchange(text))) if swapped else names
        spelling = 'original' if rename else 'route'
        canonical = f'call family {spelling} resolves to Base.cod::route'
        if swapped:
            provider = exchange(provider)
        tag = flip, rename, swapped
        sites = [f'Call.cod:{line}:15:.*' + ambiguous for line in (5, 7)]
        for value in ('1', '0', '((1))', '1 -> n', '(0) -> n'):
            run((tag, value), provider, client(uses(value, value)), errors=sites, origin=canonical)
        for v in ('256', '(256) -> n'):
            run((tag, v), provider, client(uses(v, v)), '71 71 71')
        run((tag, 'standalone'), provider, client(standalone(both)), '71 71 32' if swapped else '71 32 71')
        for typed in (uses('1:UInt64', '1:UInt8'), uses('(1:UInt64) -> n', '((1:UInt8)) -> n')):
            run((tag, 'typed'), provider, client(typed), '71 71 32')
        run((tag, 'first'), provider, client(uses('1', '1:UInt8')), errors=sites[:1], origin=canonical)
        run((tag, 'last'), provider, client(uses('1:UInt64', '0')), errors=sites[1:], origin=canonical)
        run((tag, 'in body'), in_body(provider, '1'), client(uses('1:UInt64')), errors=['Base.cod:6:43:.*' + ambiguous])
        run((tag, 'grouped body'), in_body(provider, '((1)) -> n'), client(uses('1:UInt64')),
            errors=['Base.cod:6:43:.*' + ambiguous])
        run((tag, 'wide body'), in_body(provider, '(256) -> n'), client(uses('256')), '71 71')
        run((tag, 'typed body'), in_body(provider, '1:UInt8 -> n'), client(uses('1:UInt64')), '32 71')
        no_default = provider.split('\n', 1)[1]
        run((tag, 'no default'), no_default, names(caller.split('\n', 1)[1]),
            errors=['Call.cod:4:15:.*' + ambiguous], origin=canonical)
        run((tag, 'no default wide'), no_default, names(uses('256').split('\n', 1)[1]), '71 71')
    print('Defining and selected uses', counts, flush=True)


def errors():
    canonical = 'call family original resolves to Base.cod::route'
    sites = ['Call.cod:5:15:.*' + ambiguous, 'Call.cod:7:15:.*' + ambiguous, 'Call.cod:8:33:.*code 10']
    later = 'func later() -> UInt64 { return (2:Int64) }\n'
    for cap in (None, 1, 2):
        run(('budget', cap), base, both + later, errors=sites, origin=canonical, cap=cap)
    bad = 'Call.cod:5:15:.*' + label
    run('wrong label', base, uses('1:UInt64 -> other', '0') + later, errors=[bad, *sites[1:]], origin=canonical)
    run('wrong local label', in_body(base, '1 -> other'), uses('1:UInt64'), errors=['Base.cod:6:43:.*' + label])
    run('fresh candidate', base, uses('256', '1 -> n'), errors=[sites[1]], origin=canonical)
    (root / 'Public.cod').write_text('export from "./Base.cod" route as relay;\n')
    for text, out in ((both, None), (uses('256 -> n', '1:UInt8 -> n'), '71 71 32')):
        via = edit(text, 'using "./Base.cod" { route as original, internal }',
                   'using "./Base.cod" internal; using "./Public.cod" relay as original;')
        run('re-export', base, via, out, errors=() if out else sites[:2], origin=None if out else canonical)
    run('out of range', base, uses('-1', '0'), errors=['Call.cod:5:15:.*code 2', sites[1]], origin=canonical)
    run('default still checked', base, edit(caller, 'behave @print(original(1))',
        'val high <- 256;\nbehave @print(original(high))'), errors=['Call.cod:5:13:.*eligible numeric default'])
    guard = 'generic call instantiation is outside'
    for operand in ('1:UInt8', '1:UInt8 -> n'):
        run('leftover', base, edit(caller, 'original(1)', f'original({operand}) where [here]'),
            errors=['Call.cod:5:.*' + guard])
    run('source leftover', edit(base, 'route(1:UInt64)', 'route(1:UInt64) where [here]'),
        uses('1:UInt64'), errors=['Base.cod:6:66:.*' + guard])
    # A dependent binding is outside the independent module statement walk.
    dependent = edit(both, 'behave @print(original(1));\ndefault UInt64;',
                     'val low <- original(1);\nbehave @print(low);\ndefault UInt64;')
    run('dependent', base, dependent, errors=['Call.cod:5:12:.*' + ambiguous], origin=canonical)
    print('Recovery and aliases', counts, flush=True)


def siblings():
    for flip in (False, True):
        source = reverse(base) if flip else base
        labels = edit(edit(source, 'n:UInt8', 'small:UInt8'), 'n:UInt64', 'large:UInt64')
        run(('different labels', flip), in_body(labels, '1 -> small'), uses('1 -> large', '1 -> small'), '32 71 32')
        run(('bare tie', flip), labels, caller, errors=['Call.cod:5:15:.*' + ambiguous])
        sibling = edit(source, 'n:UInt8', 'flag:bool')
        for arg in ('1', '256', '((1)) -> n'):
            run(('Boolean sibling', flip, arg), in_body(sibling, arg), uses(arg, 'true -> flag'), '71 71 32')
        without = sibling.split('\n', 1)[1]
        run(('Boolean without defaults', flip), in_body(without, '1'), uses('1', '256').split('\n', 1)[1].replace(
            'default UInt64;\n', ''), '71 71 71')
        run(('wrong candidate', flip), sibling, uses('1 -> flag'), errors=['Call.cod:5:15:.*code 2'],
            origin='call family original resolves to Base.cod::route')
        three = edit(source, 'export route', 'func route(flag:bool) -> UInt64 { return 13:UInt64 }\nexport route')
        run(('three', flip), three, uses('256', 'true -> flag'), '71 71 13')
        run(('three tie', flip), three, caller, errors=['Call.cod:5:15:.*' + ambiguous])
    print('Public parameter identity', counts, flush=True)



def ordinary():
    # Reach the ordinary interface via individual export prefixes. Also
    # check a single file where neither the family nor its use is published.
    direct = base.replace('export route', '').replace('func route', 'export func route')
    for provider, prefix in ((direct, 'individual'), (base, 'family')):
        for value in ('0', '1', '255', '(1) -> n'):
            run((prefix, value), provider, uses(value, value), errors=[
                'Call.cod:5:15:.*' + ambiguous, 'Call.cod:7:15:.*' + ambiguous])
        run((prefix, 'wide'), in_body(provider, '256'), uses('256', '256 -> n'), '71 71 71')
        run((prefix, 'typed'), provider, uses('1:UInt8', '1:UInt64 -> n'), '71 32 71')
        run((prefix, 'bindings'), provider, standalone(both), '71 32 71')
        # Return the operand itself to check delivery after contextual typing.
        echo = in_body(provider, '(256) -> n').replace('return 71:UInt64', 'return n').replace('return 32:UInt64', 'return n')
        run((prefix, 'value'), echo, uses('((257)) -> n', '255:UInt8 -> n'), '256 257 255')
        single = ''.join(line for line in provider.splitlines(keepends=True) if 'route(n:UInt8)' not in line)
        for arg in ('1', '256', '(256) -> n', '1:UInt8 -> n'):
            run((prefix, 'singleton', arg), in_body(single, arg), uses(arg), '71 71')
        local = provider.replace('export route', '').replace('export ', '')
        local = local.split('\n', 1)[1]
        for arg in ('1', '256'):
            receiving = edit(uses(arg, arg), caller.splitlines()[1],
                             'import "./Base.cod" route as original; using "./Base.cod" internal;')
            run((prefix, 'import', arg), provider, receiving, '71 71 71' if arg == '256' else None,
                ['Call.cod:5:15:.*' + ambiguous, 'Call.cod:7:15:.*' + ambiguous] if arg == '1' else ())
            text = edit(uses(arg, arg), caller.splitlines()[1], local).replace('original(', 'route(')
            lines = [i for i, line in enumerate(text.splitlines(), 1) if '@print(route(' in line]
            run((prefix, 'local', arg), provider, text, '71 71 71' if arg == '256' else None,
                [f'Call.cod:{line}:15:.*' + ambiguous for line in lines] if arg == '1' else ())
    print('Ordinary exports and binding', counts, flush=True)


def extension():
    provider = (here.parent / 'overload-selection/Base.cod').read_text()
    driver = '''using "./Base.cod" route as original
using "./Extended.cod" route as extra
using symbol "std:io" @print;
behave @print(original(1));
behave @print(extra(ARG));
behave @print(original(1));
'''
    for flip in (False, True):
        if flip:
            driver = edit(driver, driver.splitlines()[0] + '\n' + driver.splitlines()[1],
                          driver.splitlines()[1] + '\n' + driver.splitlines()[0])
        for width in ('UInt8', 'UInt64'):
            methods = f'''import "./Base.cod" route
func route(n:{width}) -> UInt64 {{ return 41:UInt64 }}
'''
            (root / 'Extended.cod').write_text(methods + 'export route\n')
            run(('typed', flip, width), provider, driver.replace('ARG', '1:UInt8 -> n'), '71 41 71')
            run(('inherited', flip, width), provider, driver.replace('ARG', 'true -> flag'), '71 32 71')
            run(('wide', flip, width), provider, driver.replace('ARG', '256 -> n'),
                '71 71 71' if width == 'UInt8' else '71 41 71')
            run(('small', flip, width), provider, driver.replace('ARG', '(1)'),
                None if width == 'UInt8' else '71 41 71',
                ['Call.cod:5:15:.*' + ambiguous] if width == 'UInt8' else (),
                'call family extra resolves to Extended.cod::route' if width == 'UInt8' else None)
            # Keep the extension eligible with a sparse or a general declaration budget.
            wide_budget = 'func other(ref x:UInt64 in S) -> UInt64 where [const owner S] { return x }\n'
            (root / 'Extended.cod').write_text(methods + 'export route\n' + wide_budget)
            run(('unrelated', flip, width), provider, driver.replace('ARG', '1:UInt8 -> n'), '71 41 71')
            # The copied label is an interval in the original spelling table.
            (root / 'Extended.cod').write_text(methods + 'export route\n#' + 'x' * 5000 + '\n')
            run(('padded', flip, width), provider, driver.replace('ARG', 'true -> flag'), '71 32 71')
    # Bind the added method within the extending module too.
    for width in ('UInt8', 'UInt64'):
        extra = (here.parent / 'overload-selection/Extended.cod').read_text().replace('UInt8', width)
        use = edit(driver, 'route as extra', 'extra').replace('ARG', '1:UInt8')
        (root / 'Extended.cod').write_text(edit(extra, 'route(n)', 'route(1:UInt8 -> n)'))
        run(('source override', width), provider, use, '71 41 71')
        (root / 'Extended.cod').write_text(edit(extra, 'route(n)', 'route(1 -> n)'))
        run(('source small', width), provider, use, '71 41 71' if width == 'UInt64' else None,
            ['Extended.cod:3:.*' + ambiguous] if width == 'UInt8' else ())
    print('Changed interpretation', counts, flush=True)


with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    published_extension()
    if baseline:
        prior()
    else:
        client_matrix()
        errors()
        siblings()
        ordinary()
        extension()
