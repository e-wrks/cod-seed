"""Call a single family through its original spelling and a using alias."""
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
modes = ('--check-declarations', '--emit-c-provider', '--run')
counts = dict.fromkeys(modes, 0)
fees = (here / 'Fees.cod').read_text()
client = (here / 'Run.cod').read_text()
three, unary, wrapper = fees.strip().split('\n\n')
left = ' where [red -> L,blue -> U]'
right = ' where [blue -> U,red -> L]'
pos = 'x,z,1:UInt64'
named = 'z -> b,x -> a,1:UInt64 -> tier'
ambiguous = 'ambiguous ordinary method selection'


def change(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new)


def check(label, source, expect='1731 1731 17', error=None, later=False):
    path = root / 'Run.cod'
    path.write_text(source)
    for mode in modes:
        with tempfile.TemporaryDirectory() as dest:
            cmd = [tool, mode, path]
            if mode == modes[1]:
                cmd.append(dest)
            result = subprocess.run(cmd, text=True, capture_output=True, timeout=60)
            message = result.stderr + result.stdout
            if error:
                if not baseline and error.startswith("Run.cod:10:19"):
                    assert re.search(r"call family charge resolves to .*/Fees.cod::fee$", message, re.M), message
                match = re.search(error, message)
                ok = 0 < result.returncode < 128 and match
                if mode == modes[1]:
                    ok = ok and not list(Path(dest).iterdir())
                if later and mode != modes[2]:
                    ok = (ok and result.returncode == 8 and 'coverage incomplete' in message
                          and 'code 10)' in message[match.end():])
            else:
                ok = result.returncode == 0
                if mode == modes[2]:
                    ok = ok and result.stdout.split() == expect.split()
                if mode == modes[1]:
                    ok = ok and all((Path(dest) / ('cod_providers.' + ext)).stat().st_size > 0 for ext in ('c', 'h'))
            if not ok:
                raise SystemExit(f'{label} {mode} expected {error or expect} got {result.returncode}\n{message}\n'
                                 + (root / 'Fees.cod').read_text() + '\n' + source)
            counts[mode] += 1


def publish(text):
    (root / 'Fees.cod').write_text(text + '\n')


def shapes():
    for readonly, reverse, local, alias, explicit in product((False, True), repeat=5):
        tag = readonly, reverse, local, alias, explicit
        sibling = unary.replace('ref flat:UInt64', 'flat:const UInt64') if readonly else unary
        methods = [three, sibling]
        if reverse:
            methods.reverse()
        body = change(wrapper, pos, named) if local else wrapper
        use = client if alias else change(client, named, pos)
        if not explicit:
            body = change(body, left, '')
            use = change(use, right, '')
        error = None
        if baseline and not readonly:
            if local:
                error = 'Fees.cod:9:12:.*call preparation for a parameter default'
            elif explicit and not alias:
                error = 'Run.cod:10:57:.*generic call instantiation'
        publish('\n\n'.join(methods + [body]))
        check(tag, use, error=error)
    print('Both calls and unary', counts, flush=True)


def isolated():
    for reverse, alias in product((False, True), repeat=2):
        family = [unary, three] if reverse else [three, unary]
        body = change(wrapper, pos, named)
        for target, replacement in [(right if alias else left, ' where [blue -> L,red -> U]'),
                                    (right if alias else left, ' where [red -> L,red -> L]'),
                                    (right if alias else left, ' where [red -> R]'),
                                    (right if alias else left, ' where [red,blue,red]'),
                                    ('z -> b', 'z -> bad'), ('z -> b', 'z -> a')]:
            bad = change(client if alias else body, target, replacement)
            bad += '\nfunc later() -> UInt64 { return (2:Int64) }\n'
            publish('\n\n'.join(family + [body if alias else bad]))
            site = 'Run.cod:10:19' if alias else 'Fees.cod:9:12'
            reason = {'z -> bad': 'no parameter with this label', 'z -> a': 'supplies a parameter more than once'}
            check((reverse, alias, replacement), bad if alias else client,
                  error=site + ':.*' + reason.get(replacement, 'code 2'), later=True)
        publish('\n\n'.join(family + [body]))
        check('unary explicit', change(client, 'charge(x)', 'charge(x -> flat) where [red -> Q]'))
        locked = change(client, '    behave @print(charge(x))',
                        '    ref locked:const UInt64 in red = x;\n    behave @print(charge(locked))')
        check('writable required', locked, error='Run.cod:12:19:.*code 7')
        publish(fees.replace('ref flat:UInt64', 'flat:const UInt64'))
        check('readonly accepted', locked)
    publish(fees)
    (root / 'Forward.cod').write_text('export from "./Fees.cod" fee as duty;\n')
    forwarded = change(client, 'using "./Fees.cod" { fee as charge, original };',
                       'using "./Fees.cod" original; using "./Forward.cod" duty as charge;')
    check('two aliases', forwarded)
    check('original family through two aliases', change(forwarded, right, ' where [blue -> L,red -> U]'),
          error='Run.cod:10:19:.*code 2')
    print('With isolated errors and access', counts, flush=True)


def numeric():
    parts = (here.parent / 'scoped-unification/Fees.cod').read_text().strip().split('\nexport ')
    methods = [parts[0], 'export ' + parts[1]]
    driver = change(client, 'in blue', 'in red').replace('31:UInt64', '43:UInt64')
    driver = change(driver, '    behave @print(charge(x))\n', '')
    body = wrapper.replace('in blue', 'in red').replace(', const owner blue', '')
    for reverse, swap in product((False, True), repeat=2):
        order = methods[::-1] if reverse else methods
        for value, clause, result in [('1:UInt8', '', '60'), ('1:UInt8', ' where [red -> U]', '1743'),
                                      ('1', ' where [red -> U]', '1743')]:
            # An earlier use cannot install its role equations on a later one.
            a, b = (named, pos) if swap else (pos, named)
            publish('\n'.join(order + [change(body, pos + ')' + left, a.replace('1:UInt64', value) + ')' + clause)]))
            expr = b.replace('1:UInt64', value) + ')' + clause
            use = change(driver, named + ')' + right, expr)
            calls = '    behave @print(charge(x,z,1:UInt8));\n'
            use = change(use, '    behave @print(original', calls + '    behave @print(original')
            check((reverse, swap, value, clause), use, f'60 {result} {result}')
        # Follow the explicit wide use with a fresh inferred use.
        body_with_clause = change(body, '1:UInt64)' + left, '1:UInt8) where [red -> U]')
        publish('\n'.join(order + [body_with_clause]))
        probe = change(driver, '1:UInt64 -> tier)' + right, '1:UInt8 -> tier)')
        probe = change(probe, '    behave @print(original', '''    behave @print(charge(x,z,1:UInt8) where [red -> U]);
    behave @print(original''')
        check(('fresh', reverse), probe, '1743 1743 60')
        check(('range', reverse), probe.replace('1:UInt8 -> tier', '256 -> tier'), '1743 1743 1743')
        for alias in (False, True):
            arg = '1:UInt8' if alias else '1'
            publish('\n'.join(order + [change(body, '1:UInt64)' + left, arg + ')')]))
            use = change(driver, '1:UInt64 -> tier)' + right, ('1' if alias else '1:UInt8') + ' -> tier)')
            check(('tie', reverse, alias), use, error=('Run' if alias else 'Fees') + '.cod:.*' + ambiguous)
        signed = '\n'.join(order).replace('tier:UInt64', 'tier:Int64').replace(
            'return a * 100:UInt64 + b', 'return if (tier < 0:Int64) { 17:UInt64 } else { 43:UInt64 }')
        for form in (pos, named):
            args = form.replace('1:UInt64', '-1')
            publish(signed + '\n' + change(body, pos + ')' + left, args + ')'))
            check(('negative', reverse, form), change(driver, named + ')' + right, args + ')'), '17 17')
    print('With ordinary specificity', counts, flush=True)


def proof_limit():
    def method(tier, roles):
        formals = ', '.join(f'{k}:const UInt64 in {v}' for k, v in zip('abcd', roles))
        owners = ', '.join('const owner ' + v for v in dict.fromkeys(roles))
        return f'export func fee({formals}, tier:{tier}) -> UInt64 where [{owners}] {{ return a }}'

    # A fourth distinct *formal* exceeds the three-equation scratch even
    # though these four loans have only two actual owners.
    args = 'x,z,x,z,1:UInt8'
    use = change(client, named + ')' + right, args + ')')
    use = change(use, '    behave @print(charge(x))', '')
    for reverse, alias, missing in product((False, True), repeat=3):
        methods = [method('UInt64' if missing else 'bool', 'ABCD'), method('UInt8', 'ABAB')]
        if reverse:
            methods.reverse()
        body = change(wrapper, 'fee(' + pos + ')' + left, 'x' if alias else 'fee(' + args + ')')
        publish('\n'.join(methods + [body]))
        site = 'Run' if alias else 'Fees'
        check(('proof', reverse, alias, missing), use, '17 17',
              site + '.cod:.*ordinary method family is outside' if missing else None)
    print('With incomplete proof controls', counts, flush=True)


def defaults():
    source = (here.parents[1] / 'level-2/argument-defaults/Conflict.cod').read_text().splitlines()
    first, second = ['export ' + line for line in source[1:3]]
    direct = '7:UInt32,8:UInt32'
    a = '7:UInt32 -> a,8:UInt32 -> b'
    b = '8:UInt32 -> b,7:UInt32 -> a'
    main = '''using "./Fees.cod" { price as charge, original }
using symbol "std:io" @print;
behave @print(original());
behave @print(charge(INPUT));
'''
    for reverse in (False, True):
        for aligned in (False, True):
            other = second
            if aligned:
                other = change(other, 'a:UInt64, b:UInt32', 'b:UInt64, a:UInt32')
                other = change(other, '2:UInt64', '(a:UInt64) * 100:UInt64 + b')
            pair = [other, first] if reverse else [first, other]
            for local, alias in [(direct, a), (a, direct), (a, b), (b, a)]:
                publish('\n'.join(pair + ['export func original() -> UInt64 { return price(' + local + ') }']))
                site = 'Fees' if not aligned or local == direct else 'Run' if alias == direct else ''
                check((reverse, aligned, local, alias), main.replace('INPUT', alias), '708 708',
                      site + '.cod:.*' + ambiguous if site else None)
        # Ordinary specificity precedes the count of defaulted inputs.
        wider = change(second, 'b:UInt32', 'b:UInt64')
        pair = [wider, first] if reverse else [first, wider]
        publish('\n'.join(pair + ['export func original() -> UInt64 { return price(' + b + ') }']))
        check(('specific first', reverse), main.replace('INPUT', a), '1 1')
    print('With written operand ranks', counts, flush=True)


def effects():
    for winner, reverse in product((False, True), repeat=2):
        methods = [three.replace('+ b', '+ @rate'), unary] if winner else [three, unary.replace('return flat', 'return @rate')]
        if reverse:
            methods.reverse()
        publish('export val symbol @rate:UInt64;\n' + '\n'.join(methods + [wrapper]).replace('export func', 'export proc'))
        # Do not invoke the unary method here. Its incoming need still counts.
        source = 'using symbol "./Fees.cod" @rate;\n' + change(client, '    behave @print(charge(x))', '')
        for omit in ('original', 'charge'):
            single = '\n'.join(line for line in source.splitlines() if '@print(' + omit not in line)
            check(('missing', winner, reverse, omit), single, error='supply is unproved')
        supplied = change(source, '    behave @print(original', '    effect @rate <- 59:UInt64;\n    behave @print(original')
        check(('installed', winner, reverse), supplied, '1759 1759' if winner else '1731 1731')
    print('With family obligations', counts, flush=True)


def extension():
    base = (here / 'Base.cod').read_text()
    extension = (here / 'Extended.cod').read_text()
    driver = (here / 'Extension.cod').read_text()
    for reverse in (False, True):
        (root / 'Base.cod').write_text(base)
        (root / 'Extended.cod').write_text(extension)
        lines = driver.splitlines()
        if reverse:
            lines[-2:] = reversed(lines[-2:])
        check(('extended', reverse), '\n'.join(lines) + '\n', '71 41' if reverse else '41 71',
              ('Run.cod:.*ordinary method family' if baseline else None))
        if not baseline:
            (root / 'Extended.cod').write_text(extension.replace('UInt8', 'UInt64'))
            check(('override', reverse), '\n'.join(lines).replace('UInt8', 'UInt64') + '\n',
                  '71 41' if reverse else '41 71')
    if not baseline:
        (root / 'Extended.cod').write_text(change(extension, 'import ', 'using '))
        check('no authority', driver, error='Extended.cod:2:6:.*name binding failed')
    print('With extension', counts, flush=True)


with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    shapes()
    if not baseline:
        isolated()
        numeric()
        proof_limit()
        defaults()
        effects()
    extension()
