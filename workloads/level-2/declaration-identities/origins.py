"""Modules § Method identities in error reports, at the normal command boundary."""
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

here = Path(__file__).resolve().parent
driver = Path(sys.argv[1]).resolve()
project = ['--project-git-url', 'https://example.org/store', '--project-stable-branch', 'stable']
# Family keys derived with the package and filename rules exercised in stable.py.
price = 'e1ed311c-2e97-853e-9298-dcc06818486c'
other = 'e46bb404-038b-8b3e-807c-0570f5a2b76e'
quote = 'c7f8c77b-3a1e-8b5e-913c-f79eeafe450f'


def reject(name, files, source, findings, *, incomplete=False, limit=None):
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / '.cod/packages').mkdir(parents=True)
        for file, text in files.items():
            (root / file).write_text(text)
        entry = Path('__main__.cod')
        (root / entry).write_text(source)
        out = root / 'out'
        out.mkdir()
        options = project + (['--max-diagnostics', str(limit)] if limit else [])
        for args in [('--check-declarations', entry), ('--emit-c-provider', entry, out),
                     (entry, out / 'object'), ('--emit-bc', entry, out / 'module.bc'), ('--run', entry)]:
            r = run([driver, *args, *options], cwd=root, capture_output=True, text=True, timeout=60)
            assert r.returncode == (8 if incomplete else 1) and not r.stdout, (name, r)
            assert not list(out.iterdir()), (name, args)
            assert ('coverage incomplete' in r.stderr) == incomplete, (name, r.stderr)
            errors = [line for line in r.stderr.splitlines() if ': error:' in line]
            notes = [line.replace(str(root) + '/', '') for line in r.stderr.splitlines() if ' UUID ' in line]
            assert len(errors) == len(findings), (name, r.stderr)
            for line, (location, call, use, origin, identity) in zip(errors, findings):
                assert '__main__.cod:' + location + ': error:' in line, (name, r.stderr)
                if use:
                    note = f'__main__.cod:{call}: note: use __main__.cod::{use} resolves to {origin} (family UUID {identity})'
                    assert notes and notes.pop(0) == note, (name, r.stderr)
            assert not notes, (name, r.stderr)
    print(name, len(findings))


relay = here.parents[1] / 'level-1/modules/reexport'
bill, link, entry = [(relay / file).read_text() for file in ('Bill.cod', 'Relay.cod', '__main__.cod')]
files = {'Bill.cod': bill, 'Relay.cod': link.replace('export import', 'export from')}
for argument, column in [('-1', 15), ('true', 19), ('41 -> wrong', 25), ('true -> n', 19), ('41, 42', 15), ('', 15)]:
    reject('fee(' + argument + ')', files, entry.replace('41', argument),
           [(f'3:{column}', '3:15', 'fee', 'Bill.cod::price', price)])
direct = entry.replace('Relay', 'Bill').replace('amount as fee', 'price').replace('fee(', 'price(')
reject('original', files, direct.replace('41', '-1'), [('3:15', '3:15', 'price', 'Bill.cod::price', price)])
reject('independent', {'Other.cod': bill}, direct.replace('Bill', 'Other').replace('41', 'true'),
       [('3:21', '3:15', 'price', 'Other.cod::price', other)])
nested = entry.replace('behave', 'using "./Other.cod" price;\nbehave').replace('41', 'price(true)')
reject('nested', {**files, 'Other.cod': bill}, nested, [('4:25', '4:19', 'price', 'Other.cod::price', other)])
reject('receiving', {**files, 'Relay.cod': link}, entry.replace('41', 'true'),
       [('3:19', '3:15', 'fee', 'Bill.cod::price', price)])
reject('unresolved', files, entry.replace('fee(', 'unknown('), [('3:15', None, None, None, None)])

offer = (here / 'Offer.cod').read_text()
unary = offer[:offer.index('func quote(item:const Parcel in O,')] + offer[offer.index('export knowhow'):]
shop = {'prices.cod': unary}
desk = (here / 'Checkout.cod').read_text()
head, alias = 'Quoted::quote', 'price'
first, second = (word + '(p, 6:UInt64)' for word in (head, alias))


def tier(line, word):
    return (line, line, word, 'prices.cod::quote', quote)


pair = [tier('9:20', head), tier('10:21', alias)]
reject('alias', shop, desk.replace(first, 'base'), pair[1:], incomplete=True)
reject('qualified', shop, desk.replace(second, 'base'), pair[:1], incomplete=True)
for a, b in [(head, alias), (alias, head), (head, head), (alias, alias)]:
    calls = desk.replace('express <- ' + head, 'express <- ' + a).replace('repeated <- ' + alias, 'repeated <- ' + b)
    found = [tier('9:20', a), tier('10:21', b)]
    reject(a + '/' + b, shop, calls, found, incomplete=True)
    if a == alias and b == head:
        reject('alias-first-budget', shop, calls, found[:1], incomplete=True, limit=1)
for limit in (1, 2):
    reject(f'budget-{limit}', shop, desk, pair[:limit], incomplete=True, limit=limit)
