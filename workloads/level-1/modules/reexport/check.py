"""Check the same published scalar call on one regular booter in five commands."""
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
DRIVER = Path(sys.argv[1]).resolve()
bill, relay, client = [(HERE / name).read_text() for name in ('Bill.cod', 'Relay.cod', '__main__.cod')]


def check(name, entry=client, link=relay, origin=bill, extra='', expected='41\n', error=None):
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / '.cod/packages').mkdir(parents=True)
        for module, text in [('Bill', origin), ('Relay', link), ('More', extra), ('__main__', entry)]:
            if text:
                (root / (module + '.cod')).write_text(text)
        source = root / '__main__.cod'
        providers = root / 'providers'
        providers.mkdir()
        obj, bc = root / 'out.o', root / 'out.bc'
        for args in [('--check-declarations', source), ('--emit-c-provider', source, providers),
                     (source, obj), ('--emit-bc', source, bc), ('--run', source)]:
            result = run([DRIVER, *args], capture_output=True, text=True, timeout=60)
            if error:
                assert result.returncode in (1, 2, 8) and not result.stdout, (name, result)
                assert error in result.stderr, (name, result)
                assert not any(providers.iterdir()) and not obj.exists() and not bc.exists(), name
            else:
                assert not result.returncode and not result.stderr, (name, result)
                assert result.stdout == (expected if args[0] == '--run' else ''), (name, result)
                if args[0] == '--emit-c-provider':
                    assert sorted(p.name for p in providers.iterdir()) == ['cod_providers.c', 'cod_providers.h']
                if args[-1] in (obj, bc):
                    assert args[-1].stat().st_size, name
    print(name, 'reject' if error else 'accept')


check('original')
check('typed', client.replace('41', '41:UInt64'))
check('split', link='import "./Bill.cod" price as amount; export amount;')
check('source', link=relay.replace('export import', 'export from'))
check('retained', client.replace('Relay', 'More'), extra='export from "./Relay.cod" amount;')
check('reinterpreted', client.replace('Relay', 'More'), extra='export import "./Relay.cod" amount;')
check('constant', origin=bill.replace('return n', 'return 73:UInt64'), expected='73\n')
check('wrong-type', client.replace('41', 'true'), error='__main__.cod:3:19:')
check('hidden', client.replace('amount as', 'price as'), error='__main__.cod:2:1:')
check('label', client.replace('41', '41 -> n'))
check('unknown-label', client.replace('41', '41 -> fee'), error='__main__.cod:3:25:')
check('private', origin=bill.replace('export ', ''), error='Relay.cod:1:1:')
check('default', client.replace('amount as fee', '').replace('fee(', 'price('),
      'default { price }\nexport import "./Bill.cod";', 'default ' + bill)
check('complete', client.replace('amount as fee', '{..}').replace('fee(', 'price('),
      'export import "./Bill.cod" {..};')
check('second-entry', origin=bill.replace('price', 'other').replace('return n', 'return 77:UInt64') + bill)
use = 'using "./Relay.cod" amount as fee;'
check('local-name', client.replace(use, use + '\nfunc price(n:UInt64) -> UInt64 { return 99:UInt64 }'))
check('two-aliases', client.replace(use, use + '\nusing "./More.cod" amount as alias;') +
      'behave @print(alias(43));\n', extra='export from "./Relay.cod" amount;', expected='41\n43\n')
check('repeat', client.replace(use, use + '\n' + use))
check('inside', client.replace('behave @print(fee(41));', 'proc show() -> void { behave @print(fee(41)) }\nshow();'))

# A subsequent import selects another receiver. A using retains the
# published interpretation and cannot grant permission to add a method.
direct = client.replace(use, use.replace('using', 'import'))
check('direct', direct)
check('renamed-output', direct.replace('@print;', '@print as @record;').replace('behave @print', 'behave @record'))
check('direct-origin', direct.replace('Relay', 'Bill').replace('amount', 'price'))
check('no-output', 'import "./Relay.cod" amount; assert amount(41) == 41:UInt64;', expected='')
check('no-extension', client.replace(use, use + '\nfunc fee(n:bool) -> UInt64 { return 99:UInt64 }'),
      error='__main__.cod:3:6: error: name binding failed')
helper = 'func extra(a:UInt64) -> UInt64 { return a }\n' + bill.replace('return n', 'return extra(n)')
check('source-helper', link=relay.replace('export import', 'export from'), origin=helper)
limit = 'Relay.cod:1:1: error: this import interpretation is outside the supported compiler profile'
check('receiver-helper', origin=helper, error=limit)
check('idle-helper', client.split('behave')[0], origin=helper, error=limit)
math = bill.replace('return n', 'return n + 1:UInt64')
check('source-add', link=relay.replace('export import', 'export from'), origin=math, expected='42\n')
check('receiver-add', origin=math, error=limit)
check('procedure', origin=bill.replace('func', 'proc'), error=limit)
check('invalid-origin', origin=bill.replace('return n', 'return true'), error='Bill.cod:1:48:')

# Local replacement and explicit predecessor calls select distinct entries.
adapt = 'func amount(n:UInt64) -> UInt64 { return 99:UInt64 }\n'
import_price = 'import "./Bill.cod" price as amount;\n'
receiving = 'using symbol "std:io" @print;\n' + import_price + adapt + 'behave @print(amount(41));\n'
check('replacement', receiving, expected='99\n')
check('predecessor', receiving.replace('99:UInt64', 'default amount(n) + 1:UInt64'), expected='42\n')
check('frozen', receiving.replace(import_price, import_price + 'using "./Bill.cod" price;\n') +
      'behave @print(price(41));', expected='99\n41\n')

other = import_price.replace('amount', 'alternate')
check('two-imports', receiving.replace(adapt, other) + 'behave @print(alternate(43));', expected='41\n43\n')
check('distinct-families', receiving.replace(adapt, other.replace('price', 'another') + adapt) +
      'behave @print(alternate(43));', origin=bill + bill.replace('price', 'another'), expected='99\n43\n')

# No published replacement view exists for these forms. The unmodified
# defining entry would give the wrong result if reused through the relay.
check('publish-replacement', link=relay + adapt, error='Relay.cod:1:1: error: name binding failed')
check('publish-earlier', link=adapt + relay, error='Relay.cod:2:1: error: name binding failed')
check('publish-separately', link=import_price + 'export amount;\n' + adapt, error='Relay.cod:2:8:')
for label, pair in [('first', other + relay), ('last', relay + other)]:
    check('changed-alias-' + label, link=pair + adapt.replace('amount', 'alternate'),
          error='Relay.cod:3:6: error: name binding failed')
check('override-relay', direct.replace(use.replace('using', 'import'),
      use.replace('using', 'import') + '\n' + adapt.replace('amount', 'fee')), error='__main__.cod:3:6:')
