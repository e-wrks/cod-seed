#!/usr/bin/env python3
"""Modules § Stable UUID derivation. Observe keys, then use the ordinary command."""
from hashlib import sha256
from pathlib import Path
from uuid import UUID
import os
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
driver = Path(sys.argv[1]).resolve()
stage = driver.parents[1]
build = stage.parent if stage.name == 'checked' else stage
trusted = driver.name == 'cod-seed'
observer = build / 'identity/bin' / ('trusted' if trusted else 'second' if stage.name == 'checked' else 'first')
url = 'https://example.org/store'
cod = UUID('2dc9d982-6c87-4666-9b48-170605f0bf3f').bytes
refs = '''b742aa36-c96b-8b68-b2eb-2ea702de6b48
be6a1469-34d2-88cd-840e-3568874875bb
2b4a3c80-33b3-8f13-b10f-74cf9414dbc3
2e2da690-64c0-83c5-8c63-0f35d68b428b
d9a5ad57-0a8d-849f-adbd-fa3946f1a404
893e5625-602a-8100-b2f1-ee5117d94aa6
e927747e-e012-8ab6-bece-fc0c83c95624
ddc43032-9ffd-8cb8-9f55-66f8fd5d68ae
ff86793e-444f-8560-bc09-224d82fb3c80'''.split()


def frame(*fields):
    values = (x.encode() if isinstance(x, str) else x for x in fields)
    return b''.join(len(x).to_bytes(4, 'big') + x for x in values)


def uuid(digest):
    x = bytearray(digest[:16])
    x[6] = x[6] % 16 + 128
    x[8] = x[8] % 64 + 128
    return bytes(x)


def derive(parent, *fields):
    return uuid(sha256(parent + frame(*fields)).digest())


def keys(branch='stable', path='shipping.cod', parcel='Parcel'):
    p = derive(cod, 'package', url, branch)
    t = derive(p, 'type', path, parcel)
    h, v = (derive(p, 'knowhow', path, name) for name in ('ByWeight', 'ByVolume'))
    w, b = (derive(head, 'family', 'cmp') for head in (h, v))
    f = derive(p, 'family', path, 'quote')
    item = frame('const-ref', t, '0')
    first = derive(p, 'method', path, f, frame('free'), frame(item))
    u64 = derive(derive(cod, 'catalog', 'builtin'), 'type', 'cod/lang', 'UInt64')
    tier = derive(p, 'method', path, f, frame('free'), frame(item, frame('val', u64)))
    pair = frame(item, frame('const-ref', t, '1'))
    methods = [derive(p, 'method', path, op, frame('implementation', head, t), pair)
               for op, head in ((w, h), (b, v))]
    return [p, t, h, v, w, b, f, first, tier, *methods]


def src(name):
    return (HERE / (name + '.cod')).read_text()


def run(*args, reject=False, trace=False):
    env = os.environ.copy()
    if trace:
        env['COD_KEY_TRACE'] = str(home / 'trace')
    cmd = subprocess.run(args, cwd=home, env=env, capture_output=True, text=True, timeout=60)
    assert (cmd.returncode in (1, 2, 8) and 'error:' in cmd.stderr) if reject else (
        cmd.returncode == 0 and not cmd.stderr), cmd
    return cmd


def package(branch):
    return ['--project-git-url', url, '--project-stable-branch', branch] if branch else []


def trace(client, branch):
    (home / '__main__.cod').write_text(client)
    (home / 'trace').write_bytes(b'')
    args = ['--translate', '__main__.cod', '--emit-llvm', 'main.ll'] if trusted else ['--check-declarations', '__main__.cod']
    run(observer, *package(branch), *args, trace=True)
    seen = set()
    for line in (home / 'trace').read_text().splitlines():
        key, digest = map(bytes.fromhex, line.split())
        assert sha256(key).digest() == digest
        assert not key[16:].startswith(frame('module')), 'intermediate module key'
        seen.add(uuid(digest))
    return seen


def probe(name, module, client, path='shipping.cod', branch='stable', parcel='Parcel', removed=False):
    (home / path).write_text(module)
    seen = trace(client, branch)
    want = keys(branch, path, parcel)
    if removed:
        del want[8]
    assert set(want) <= seen, (name, [str(UUID(bytes=x)) for x in want if x not in seen])
    assert not (set(keys()) - set(want)) & seen, name
    assert derive(want[0], 'family', path, 'cmp') not in seen
    assert derive(derive(cod, 'catalog', 'builtin'), 'symbol', 'std:io', 'print') in seen
    print(name, 'matched', len(want))


def command(client, output):
    (home / '__main__.cod').write_text(client)
    args = package('stable')
    if trusted:
        run(driver, *args, '--translate', '__main__.cod', '--emit-llvm', 'main.ll')
        run(build / 'bin/clang', 'main.ll', build / 'lib/libcod-runtime.a', '-o', 'run')
        actual = run('./run')
    else:
        actual = run(driver, *args, '--run', '__main__.cod')
    assert actual.stdout == output, actual


def reject(client, expected, branch='stable'):
    (home / '__main__.cod').write_text(client)
    with tempfile.TemporaryDirectory(dir=home) as out:
        for flag in ('--check-declarations', '--emit-c-provider', '--run'):
            args = [flag, '__main__.cod'] + ([out] if flag == '--emit-c-provider' else [])
            result = run(driver, *package(branch), *args, reject=True)
            assert not list(Path(out).iterdir()) and not result.stdout
            assert all(s in result.stderr for s in expected), result.stderr


normal = keys()
assert [str(UUID(bytes=x)) for x in normal[:8] + [keys('legacy')[0]]] == refs
heads = src('shipping')
methods = src('Methods')
quotes = src('Offer').split('export data Parcel { mass:UInt64 }')[1]
module = heads + methods + quotes
client = src('Qualified')
with tempfile.TemporaryDirectory() as directory:
    for copy in ['original', 'moved']:
        home = Path(directory) / copy
        (home / '.cod/packages').mkdir(parents=True)
        probe(copy, module, client)
        command(client, '41\n')
    probe('reordered', heads.replace('ByWeight[T]', 'Temp[T]').replace(
        'ByVolume[T]', 'ByWeight[T]').replace('Temp[T]', 'ByVolume[T]') + methods +
        quotes.replace('owner O', 'owner Place').replace('in O)', 'in Place)').replace(
            'in O,', 'in Place,').replace('17:UInt64', '18:UInt64'), client)
    start = quotes.index('func quote(item:', quotes.index('17:UInt64'))
    end = quotes.index('export knowhow')
    tier, rest = quotes[start:end], quotes[end:]
    reverse = 'export ' + tier + quotes[:start].replace('export func', 'func') + rest
    probe('reordered methods', heads + methods + reverse, client)
    probe('removed tier', heads + methods + quotes[:start] + quotes[end:], client, removed=True)
    probe('legacy', module, client, branch='legacy')
    (home / 'archive').mkdir()
    probe('moved directory', module, client.replace('shipping.cod', 'archive/shipping.cod'), path='archive/shipping.cod')
    probe('moved definition', module, client.replace('shipping.cod', 'cargo.cod'), path='cargo.cod')
    probe('rename', module.replace('Parcel', 'Item'), client.replace('Parcel', 'Item'), parcel='Item')
    (home / 'relay.cod').write_text('''using "./shipping.cod" { Item as Parcel, ByWeight, ByVolume }
export Parcel;
export ByWeight;
export ByVolume;
''')
    old_name = client.replace('shipping.cod', 'relay.cod')
    probe('rename behind original alias', module.replace('Parcel', 'Item'), old_name, parcel='Item')
    command(old_name, '41\n')
    probe('reuse', module.replace('mass:UInt64, volume:UInt64', 'volume:UInt64, mass:UInt64'), client)
    (home / 'shipping.cod').write_text(module)
    assert set(normal).isdisjoint(trace(client, '')), 'loose input claimed a package ID'
    command(client, '41\n')
    (home / 'relay.cod').write_text('''using "./shipping.cod" { Parcel as Item, ByWeight as Mass, ByVolume as Size }
export Item;
export Mass;
export Size;
''')
    indirect = client.replace('shipping.cod', 'relay.cod').replace('ByWeight', 'Mass').replace(
        'ByVolume', 'Size').replace('Parcel', 'Item')
    probe('facade', module, indirect)
    command(indirect, '41\n')
    checkout = src('Checkout').replace('prices.cod', 'shipping.cod').replace('    assert base', '''    behave @print(base)
    behave @print(express)
    behave @print(repeated)
    assert base''') + '''
using symbol "std:io" @print
proc run() -> void {
    const ref item = make Parcel { mass <- 3:UInt64; volume <- 8:UInt64 }
    checkDesk(item)
}
run();
'''
    command(checkout, '17\n23\n23\n')
    (home / 'shipping.cod').write_text(module + src('Freight'))
    command(src('Shared'), '12\n')
    (home / 'shipping.cod').write_text(module)
    (home / 'Types.cod').write_text('''export knowhow Bounds[T] {
    export func low(a:const T in A, b:const T in B) -> UInt64 forall[const owner A, const owner B]
}
''')
    block = '''using symbol "std:io" @print
import "./Types.cod" Bounds;
data Parcel { code:UInt64 }
knowhow Bounds[Parcel] {
    func low(a:const Parcel in A, b:const Parcel in B) -> UInt64 forall[const owner A, const owner B] { return 17:UInt64 }
}
behave @print(41:UInt64);
'''
    got = trace(block, 'stable')
    head = derive(normal[0], 'knowhow', 'Types.cod', 'Bounds')
    family = derive(head, 'family', 'low')
    item = derive(normal[0], 'type', '__main__.cod', 'Parcel')
    pair = frame(frame('const-ref', item, '0'), frame('const-ref', item, '1'))
    context = frame('implementation', head, item)
    assert {head, family, item, derive(normal[0], 'method', '__main__.cod', family, context, pair)} <= got
    assert derive(normal[0], 'method', 'Types.cod', family, context, pair) not in got
    command(block, '41\n')
    if not trusted:
        roles = """using symbol "std:io" @print
cap Service { val @fee:UInt64 }
cap Billing { val @fee:UInt64 }
data Parcel { mass:UInt64 }
func Parcel(n:UInt64) { mass <- n }
proc test() -> void {
    const ref x = make Parcel(11)
    behave @print(x.mass)
}
test();
"""
        observed = trace(roles, 'stable')
        for name in ['Service', 'Billing']:
            scope = derive(normal[0], 'cap', '__main__.cod', name)
            assert derive(scope, 'symbol', 'fee') in observed
        assert derive(normal[0], 'symbol', '__main__.cod', 'fee') not in observed
        assert derive(derive(normal[0], 'type', '__main__.cod', 'Parcel'), 'constructor', 'Parcel') in observed
        assert derive(normal[0], 'family', '__main__.cod', 'Parcel') not in observed
        command(roles, '11\n')
        reject('using "./shipping.cod" cmp;\n', ['ByWeight::cmp', 'ByVolume::cmp', refs[4], refs[5]])
        reject(checkout.replace('Quoted::quote(item)', 'price(item, 6:UInt64)'),
               ['__main__.cod::price', 'shipping.cod::quote', refs[6]])
        for first, second in [('ByWeight', 'ByVolume'), ('ByVolume', 'ByWeight')]:
            failing = f'''using "./shipping.cod" {{ Parcel, {first} as Chosen, {second} as Other }}
proc need(a:const T in A, b:const T in B) -> bool ∀[T, Other[T], const owner A, const owner B] {{
    Chosen::cmp(a, b):void
    return true
}}
proc call() -> void {{
    const ref x = make Parcel {{ mass <- 2:UInt64; volume <- 8:UInt64 }}
    assert need(x, x)
}}
call();
'''
            reject(failing, ['__main__.cod::Chosen::cmp', f'shipping.cod::{first}::cmp',
                             refs[4 if first == 'ByWeight' else 5]])
        reject('using "./shipping.cod" cmp;\n', ['ByWeight::cmp', 'ByVolume::cmp'], branch='')
        witness = derive(normal[3], 'family', 'weigh')
        both = (heads + methods).replace('[T] {', '[T] {\n    export proc weigh(x:const T in O) -> UInt64 ∀[const owner O]').replace(
            '[Parcel] {', '[Parcel] {\n    export func weigh(x:const Parcel in O) -> UInt64 ∀[const owner O] { return x.mass }')
        (home / 'shipping.cod').write_text(both + src('Freight').replace('FreightOrder[T] {', 'FreightOrder[T] ∀[ByWeight[T]] {'))
        (home / 'fees.cod').write_text(src('Fees'))
        missing = ['fees.cod::Weight::weigh', 'shipping.cod::ByVolume::weigh', str(UUID(bytes=witness))]
        reject(src('Bill'), missing)
        (home / 'relay.cod').write_text('using "./shipping.cod" { ByVolume as Size, FreightOrder }\nexport Size; export FreightOrder;\n')
        (home / 'fees.cod').write_text(src('Fees').replace('shipping.cod', 'relay.cod').replace('ByVolume', 'Size'))
        reject(src('Bill'), missing)
    print('trusted translation' if trusted else 'checked diagnostics and delivery', 'passed')
