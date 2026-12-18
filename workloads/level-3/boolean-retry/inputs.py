"""Derive private clients from the pinned shipment application and preserve the intermediate edits."""
from itertools import product
from pathlib import Path
import re
from subprocess import check_output, run

here = Path(__file__).resolve().parent
root = here.parents[2]
historical = here.parent / 'action-syntax-and-pcl/clients'
pin = '1aabc5c2841e4bda44caa509d21312463cf190c0'
policies = list(product(range(2), repeat=3))
pairs = list(product(policies, repeat=2))
saved = 'eligibility(desk.item, desk.customer, desk.supervisor)'
later = 'func later() -> UInt64 { return (2:Int64) }\n'
desk = (here / 'Desk.inc').read_text()
setup = desk.split('    effect @stock')[0]
end = '}\ncompare();\n'
retry = 'either(q, alternative)'


def delta(before, after):
    changes = sum(a != b for a, b in zip(before.splitlines(), after.splitlines(), strict=True))
    return changes, len(after.encode()) - len(before.encode())


def stage(work, repo):
    # No edits to the original archive. The two old entries sit beside their imports.
    original = work / 'original'
    original.mkdir()
    archive = check_output(['git', '-C', repo, 'archive', pin, 'applications/monad'])
    run(['tar', '-xf', '-', '-C', original], input=archive, check=True)
    original /= 'applications/monad'
    tail = (historical / 'Eligibility.tail').read_text()
    (original / 'Earlier.cod').write_text((original / 'shipping.cod').read_text() + '\n' + tail)
    clients = work / 'clients'
    for p in sorted(historical.rglob('*.cod')):
        name = p.relative_to(historical)
        old = (original / name).read_text()
        edit = old.replace('(<|>)', 'either').replace('customer <|> supervisor', 'either(customer, supervisor)')
        inferred = re.sub(r' from \(@[^)]+\)', '', edit)
        assert inferred == p.read_text(), name
        new = inferred.replace('where [', '∀[')
        costs = delta(old, edit), delta(edit, inferred), delta(inferred, new)
        print(name, *costs)
        if name.name == 'shipping.cod':
            assert costs == ((2, 6), (13, -401), (10, -30))
        out = clients / name
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(new)

    old = check_output(['git', '-C', root, 'show', '1259b0c:booter/library/monad/__modu__.cod'], text=True)
    new = (work / 'test/booter/library/monad/__modu__.cod').read_text()
    assert new == (work / 'base/booter/library/monad/__modu__.cod').read_text()
    old = old[old.index('export data (<|>)'):old.index('export data (<$>)')]
    new = new[new.index('export data either'):new.index('export data (<$>)')]
    rename, before = old.replace('(<|>)', 'either'), new.replace('∀[', 'where [')
    print('receiver and worker', delta(old, rename), delta(rename, before), delta(before, new))
    assert len(old.encode()) == 568 and len(new.encode()) == 486

    ship = (clients / 'shipping.cod').read_text() + '\n'
    demo = (original / 'demo.cod').read_text().splitlines(True)
    compare = ''.join(demo[:7] + demo[70:77])
    assert 'return stocked(article) && (preapproved(customer) || consult_supervisor(team))' in compare
    return original, clients, ship, compare, tail


def explicit(compare):
    return compare + ''.join(
        f'behave @print(if (eligible(1,2,3,{s},{a},{d})) {{ 1:UInt64 }} else {{ 0:UInt64 }});\n'
        for row in pairs for s, a, d in row)


def matrix(change=''):
    calls = []
    for first, second in pairs:
        for i, (s, a, d) in enumerate((first, second)):
            rule = 'fresh' if i and change == 'lookup' else 'saved'
            if i and change == 'frozen':
                d = first[2]
            calls.append(f'    run({rule},{s},{a},{d});\n')
    return (here / 'Run.inc').read_text() + setup + ''.join(calls) + end


def reverse(source):
    lines = source.splitlines(keepends=True)
    for a, b in [('action tested =', 'action parsed ='), ('if (tested())', 'if (parsed())')]:
        i, j = [next(k for k, line in enumerate(lines) if mark in line) for mark in (a, b)]
        lines[i], lines[j] = lines[j], lines[i]
    return ''.join(lines)


def missing(ship):
    omit = setup + '''    effect @stock <- 0:UInt64;
    effect @approval <- 1:UInt64;
    behave @print(if (saved()) { 1:UInt64 } else { 0:UInt64 });
''' + end
    yield 'Skipped', ship + omit
    yield 'Preapproved', ship + omit.replace('stock <- 0', 'stock <- 1')
    yield 'Entered', ship + omit.replace('stock <- 0', 'stock <- 1').replace('approval <- 1', 'approval <- 0')
    yield 'Expired', ship.replace('    action rule = both', '    effect @on_duty <- 1:UInt64;\n    action rule = both') + omit
    for symbol, value in [('stock', 1), ('approval', 0), ('on_duty', 0)]:
        yield 'Without' + symbol, ship + desk.replace(f'    effect @{symbol} <- {value}:UInt64;', '')
    yield 'Raw', ship + omit.replace(saved, 'either(desk.customer, desk.supervisor)')
    yield 'Inline', ship + omit.replace(saved, 'both(desk.item, either(desk.customer, desk.supervisor))')
    names = ''.join(f'    action {k}:[-> bool] in desk = desk.{k};\n' for k in ('item','customer','supervisor'))
    yield 'Named', ship + omit.replace('    action saved', names + '    action saved').replace(
        saved, 'both(item, either(customer, supervisor))')
    local = '''proc decision() -> bool { return @on_duty != 0:UInt64 }
data Local { n:UInt64 }
const proc Local.(())() -> bool { return decision() }
'''
    yield 'Local', ship + local + omit.replace(saved, 'both(desk.item,make Local in desk { n <- 3:UInt64 })')


def desk_cases(ship):
    mark = 'proc mark(n:UInt64) -> UInt64 { behave @print(n); return n }\n'
    marked = 'eligibility(make StockCheck in desk { article <- mark(1) }, ' \
             'make Preapproval in desk { account <- mark(2) }, make Supervisor in desk { team <- mark(3) })'
    yield 'Marked', ship + mark + desk.replace(saved, marked, 1)
    yield 'Desk', ship + desk
    yield 'Cold', ship + setup + end
    yield 'Loan', dict(missing(ship))['Skipped'].replace('both(item, either(customer, supervisor))', 'both(item, customer)')
    yield 'Matrix', ship + matrix()
    yield 'Lookup', ship + matrix('lookup')
    yield 'Frozen', ship + matrix('frozen')
    yield 'Fresh', ship + matrix().replace('run(saved,','run(fresh,')
    argument = 'make Supervisor in desk { team <- mark(3) } -> supervisor, ' \
               'make Preapproval in desk { account <- mark(2) } -> customer, ' \
               'make StockCheck in desk { article <- mark(1) } -> item'
    yield 'Reversed', ship + mark + desk.replace(saved, f'eligibility({argument})', 1)
    steps = '''    const ref a = make StockCheck in desk { article <- mark(1) };
    const ref b = make Preapproval in desk { account <- mark(2) };
    const ref c = make Supervisor in desk { team <- mark(3) };
    action saved = eligibility(a,b,c);'''
    yield 'Prepared', ship + mark + matrix().replace(f'    action saved = {saved};', steps)


def choices():
    common = (here / 'Common.cod').read_text()
    three = (here / 'Three.cod').read_text()
    fault = (here / 'Fault.cod').read_text()
    yield 'Common', common
    yield 'Reverse', reverse(common)
    yield 'Three', three
    yield 'ReverseThree', reverse(three)
    parents = 'data Answer <: Parsing;\ndata Answer <: Ordinary;'
    yield 'Swapped', common.replace(parents, '\n'.join(reversed(parents.splitlines())))
    yield 'NoParent', common.replace(parents, '\n')
    plain = common.replace('data Answer <: Ordinary;', '''data Plain <: Ordinary { bit:bool }
const proc Plain.(())() -> bool { return self.bit }''').replace(
        'with Ordinary in g = f;', 'with Ordinary in g = make Plain in g { bit <- false };')
    yield 'Plain', plain
    yield 'Missing', plain.replace(retry, 'q <|> alternative') + later
    yield 'Ordinary', common.replace(retry, 'q <|> alternative') + later
    yield 'OtherOrder', reverse(common).replace(retry, 'q <|> alternative') + later
    marker = common.replace('{ Parsing, Alternative }', 'Parsing')
    yield 'Marker', marker.split('    action tested')[0] + '}\ncompare();\n'
    yield 'NoEvidence', marker + later
    yield 'Fault', fault
    yield 'Uncaught', fault.replace('    try {', '    {').replace(
        ' catch (failure:const Stop) { behave @print(failure.marker + 10:UInt64) }', ''
    ) + 'proc later() -> UInt64 { throw Stop { marker <- 7:UInt64 } }\n'
    # Hold both checked sets fixed and name the receiver returned by either.
    pair = fault.replace('Next.(())() -> bool {', 'Next.(())() -> bool throwing Stop {').replace(
        'action tested', 'const ref pair').replace('    behave @print(9', '    action tested = pair;\n    behave @print(9')
    yield 'Inferred', pair
    yield 'Spelled', pair.replace('const ref pair', 'const ref pair:const either[Stop, Stop] in g')
    yield 'Renamed', pair.replace('"monad" either', '"monad" either as retry').replace('= either(', '= retry(')
