#!/usr/bin/env python3
"""v0.7.0 Modules, declaration identity. Use one regular booter per run."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
DRIVER = Path(sys.argv[1]).resolve()
BUILD = DRIVER.parents[1]
if BUILD.name == 'checked':
    BUILD = BUILD.parent


def source(name):
    return (HERE / (name + '.cod')).read_text()


def invoke(*args, rejected=False):
    proc = subprocess.run(args, capture_output=True, text=True, timeout=90)
    if rejected:
        assert proc.returncode in (1, 2, 8) and not proc.stdout and 'error:' in proc.stderr, (args, proc)
    else:
        assert proc.returncode == 0 and not proc.stderr, (args, proc)
    return proc


def check(name, text, expected='', reject=None, translate=False, notes=(), families=()):
    command.write_text(text)
    with tempfile.TemporaryDirectory(dir=home) as directory:
        provider = Path(directory)
        for mode in ('--check-declarations', '--emit-c-provider', '--run'):
            args = [DRIVER, mode, command]
            if mode == '--emit-c-provider':
                args.append(provider)
            proc = invoke(*args, rejected=reject is not None)
            if reject is not None:
                assert reject in proc.stderr and not list(provider.iterdir()), (name, proc.stderr)
                for note in notes:
                    assert proc.stderr.count(note) == 1, (name, proc.stderr)
                if name == 'missing-both' or name in ('weight-first-bare', 'volume-first-bare'):
                    ids = re.findall(r'\(family UUID ([0-9a-f-]{36})\)', proc.stderr)
                    assert len(ids) == 2 and (ids[0] == ids[1]) == (name == 'missing-both'), (name, proc.stderr)
                if families:
                    pairs = re.findall(r'::(\w+)::weigh resolves to .*?shipping\.cod::\w+::weigh '
                                       r'\(family UUID ([0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12})\)', proc.stderr)
                    assert tuple(head for head, _ in pairs) == families, (name, proc.stderr)
                    if len(pairs) == 3:
                        assert pairs[0][1] == pairs[1][1] != pairs[2][1], pairs
            elif mode == '--emit-c-provider':
                assert sorted(p.name for p in provider.iterdir()) == ['cod_providers.c', 'cod_providers.h']
            else:
                assert proc.stdout == (expected if mode == '--run' else ''), (name, proc.stdout)
        if translate and len(sys.argv) > 2:
            llvm = home / 'test.ll'
            binary = home / 'test'
            invoke(BUILD / 'bin/cod-seed', '--translate', command, '--emit-llvm', llvm)
            invoke(BUILD / 'bin/clang', llvm, BUILD / 'lib/libcod-runtime.a', '-o', binary)
            assert invoke(binary).stdout == expected
    print(name, 'rejected' if reject else 'passed')


with tempfile.TemporaryDirectory() as directory:
    home = Path(directory)
    command = home / '__main__.cod'
    for stem in ('prices', 'other'):
        (home / (stem + '.cod')).write_text(source('prices'))
    desk = home / 'desk.cod'
    desk.write_text(source('desk'))
    client = source('client')
    direct = client.replace('desk.cod" { Quote as Offer, var @desk', 'prices.cod" { Price as Offer, var @rate')
    for case, text in [('direct', direct), ('facade', client)]:
        check(case, text, '3\n5\n7\n3\n', translate=True)
        check(case + '-foreign', text.replace('11:Offer', '11:Fee'), reject='__main__.cod:13:')
    desk.write_text(source('desk').replace('export var', 'export proc'))
    check('wrong-publication', client, reject='desk.cod:4:')
    shipping = home / 'shipping.cod'
    heads = 'using "./shipping.cod" { ByWeight, ByVolume }\nusing symbol "std:io" @print;\nbehave @print(41:UInt64);\n'
    for label, text in [('weight-first', source('shipping')), ('volume-first', source('shipping')
                        .replace('knowhow ByWeight', 'knowhow Temp')
                        .replace('knowhow ByVolume', 'knowhow ByWeight')
                        .replace('knowhow Temp', 'knowhow ByVolume'))]:
        shipping.write_text(text)
        check(label, heads, '41\n', translate=True)
        check(label + '-bare', 'using "./shipping.cod" cmp;\n', reject='__main__.cod:1:24:',
              notes=('select distinct aliases',
                     'shipping.cod::ByWeight::cmp', 'shipping.cod::ByVolume::cmp'))
        # Reusing the short name in another head must not disable checks
        # on the second head's own requirements.
        duplicate = text[:text.rindex('}')] + text[text.rindex('    export proc'):]
        shipping.write_text(duplicate)
        check(label + '-duplicate', heads, reject='shipping.cod:14:17:')

    # Independent product result with no region or other construction in
    # the consumer that could accidentally provide the aggregate plan.
    (home / 'words.cod').write_text("""export data Words { high:UInt64, low:UInt64 }
export func pair(high:UInt64, low:UInt64) -> val Words {
    return make Words { high <- high; low <- low }
}
""")
    check('value-result', """using "./words.cod" { Words, pair }
using symbol "std:io" @print
proc run() -> void {
    val a <- pair(41, 42)
    behave @print(a.high)
    behave @print(a.low)
}
run();
""", '41\n42\n', translate=True)
    methods = source('Methods')
    (home / 'Weight.cod').write_text(source('Weight'))
    qualified = source('Qualified')
    aliased = qualified.replace('ByWeight, ByVolume,', 'ByVolume { cmp as compareVolume }, ByWeight { cmp as compareWeight },')
    aliased = aliased.replace('ByWeight::cmp', 'compareWeight').replace('ByVolume::cmp', 'compareVolume')
    helper = qualified.replace('ByVolume,', 'ByVolume { cmp },').replace(
        'using "ordering"', 'using "./Weight.cod" compare\nusing "ordering"')
    helper = helper.replace('ByWeight::cmp', 'compare').replace('ByVolume::cmp', 'cmp')
    free = qualified.replace('proc test()', '''func cmp(a:const Parcel in L, b:const Parcel in R) -> Ordering
    ∀[const owner L, const owner R] { return EQ }
proc test()''').replace('assert heavy', 'assert cmp(a, b) == EQ\n    assert heavy')
    both = 'using "./shipping.cod" { ByWeight { cmp }, ByVolume { cmp }, Parcel }\n'
    prefix, weight, volume = source('shipping').split('export knowhow ')
    data, by_weight, by_volume = methods.split('export knowhow ')
    for first, requirements, bodies in [('weight', (weight, volume), (by_weight, by_volume)),
                                 ('volume', (volume, weight), (by_volume, by_weight))]:
        declarations = prefix + ''.join('export knowhow ' + head for head in requirements)
        for order, pair in [('same', bodies), ('other', bodies[::-1])]:
            label = first + '-' + order
            shipping.write_text(declarations + data + ''.join('export knowhow ' + body for body in pair))
            for name, text in [('qualified', qualified), ('aliases', aliased), ('free', free), ('helper', helper)]:
                check(label + '-' + name, text, '41\n', translate=True)
            check(label + '-conflict', both, reject='__main__.cod:1:',
                  notes=('shipping.cod::ByWeight::cmp', 'shipping.cod::ByVolume::cmp'))

    shipping.write_text(source('shipping') + data + 'export knowhow ' + by_volume)
    for label, text, line in [('qualified', qualified, 7), ('helper', helper, 8)]:
        check(label + '-absent-weight', text, reject=f'__main__.cod:{line}:18:',
              notes=('no selected knowhow implementation',))
    for label, bad, note in [('wrong-method', by_weight.replace('func cmp', 'func other'), 'every required knowhow operation'),
                             ('wrong-contract', by_weight.replace('-> Ordering', '-> bool'), 'required knowhow signature')]:
        shipping.write_text(source('shipping') + data + 'export knowhow ' + bad)
        check(label, heads, reject='shipping.cod:17:17:', notes=(note,))

    check("host-identities", source("Host"), "41\n")

    # A caller importing ByVolume's cmp must not bind a definition-site
    # ByWeight::cmp, with or without a bare import in the definition.
    shipping.write_text(source('shipping') + methods)
    for qualifier, suffix in [('ByWeight', ' { cmp }'), ('ByWeight', ''), ('Weight', '')]:
        definition = source('Weight').replace('ByWeight { cmp }',
            'ByWeight' + (' as Weight' if qualifier == 'Weight' else suffix))
        definition = definition.replace('ByWeight[T]', qualifier + '[T]')
        (home / 'Weight.cod').write_text(definition.replace('return cmp', 'return ' + qualifier + '::cmp'))
        check('qualified-definition-' + qualifier + ('-also-bare' if suffix else ''), helper, '41\n', translate=True)

    # The second route names the same comparison. Keep the head
    # constraint in the helper independent from the caller's bare cmp.
    freight = source('Freight')
    shared = source('Shared')
    both_heads = source('shipping') + data
    bodies = 'export knowhow ' + by_weight + 'export knowhow ' + by_volume
    combined = both_heads + bodies + freight
    qualified = shared.replace('ByWeight { cmp }, FreightOrder { cmp, surcharge }', 'FreightOrder')
    qualified = qualified.replace('assert cmp(', 'assert FreightOrder::cmp(').replace('print(surcharge(', 'print(FreightOrder::surcharge(')
    (home / 'Compare.cod').write_text(source('Weight').replace('ByWeight', 'FreightOrder'))
    constrained = qualified.replace('using "ordering"', 'using "./Compare.cod" compare\nusing "ordering"')
    constrained = constrained.replace('FreightOrder::cmp(', 'compare(')
    for label, text in [('original-first', combined), ('reference-first', both_heads + freight + bodies)]:
        shipping.write_text(text)
        check(label + '-shared', shared, '12\n', translate=True)
        check(label + '-qualified', qualified, '12\n', translate=True)
        check(label + '-constrained', constrained, '12\n', translate=True)
        check(label + '-volume-conflict', shared.replace('Parcel }', 'ByVolume { cmp }, Parcel }'),
              reject='__main__.cod:1:', notes=('shipping.cod::ByWeight::cmp', 'shipping.cod::ByVolume::cmp'))

    (home / 'relay.cod').write_text("""using "./shipping.cod" { FreightOrder as Freight, ByWeight as Mass, Parcel as Item }
export Freight;
export Mass;
export Item;
""")
    via = shared.replace('shipping.cod', 'relay.cod').replace('FreightOrder', 'Freight')
    via = via.replace('ByWeight', 'Mass').replace('Parcel', 'Item')
    check('two-facade-paths', via, '12\n', translate=True)
    check('one-facade-path', via.replace('Mass { cmp }, ', ''), '12\n', translate=True)

    for label, text in [('missing-original', both_heads + 'export knowhow ' + by_volume + freight),
                        ('different-term', combined.replace('using ByWeight[T]', 'using ByWeight[Parcel]')),
                        ('wrong-member', combined.replace('::cmp', '::other')),
                        ('replacement', combined.replace('    export func surcharge',
                            '    export func cmp(a:const Parcel in L, b:const Parcel in R) -> Ordering '
                            '∀[const owner L, const owner R] { return EQ }\n    export func surcharge'))]:
        shipping.write_text(text)
        check(label, heads, reject='shipping.cod:')
    shipping.write_text(combined.replace('export FreightOrder { cmp }', ''))
    check('hidden-reference', shared, reject='__main__.cod:1:')
    check('hidden-qualified', qualified, reject='__main__.cod:7:')

    # #84. A reference to cmp alone supplies precisely that operation.
    # The whole ByWeight prerequisite supplies weigh without renaming it.
    charge = source('Charge')
    weight_head = source('shipping').replace('ByWeight[T] {', '''ByWeight[T] {
    export proc weigh(x:const T in O) -> UInt64 ∀[const owner O]''')
    weight_methods = methods.replace('ByWeight[Parcel] {', '''ByWeight[Parcel] {
    export func weigh(x:const Parcel in O) -> UInt64 ∀[const owner O] { return x.mass }''')
    shipping_fee = freight.replace('x.mass', 'x.volume')
    shared_only = weight_head + weight_methods + shipping_fee
    whole = shared_only.replace('FreightOrder[T] {', 'FreightOrder[T] ∀[ByWeight[T]] {')
    fee = charge.replace('ByWeight::weigh', 'FreightOrder::surcharge')
    missing = 'shipping.cod::ByWeight::weigh'
    shipping.write_text(shared_only)
    check('weight-direct', charge.replace('FreightOrder[T]', 'ByWeight[T]'), '12\n3\n', translate=True)
    check('fee-direct', fee, '3\n3\n', translate=True)
    check('shared-idle', charge.split('proc bill')[0])
    check('only-cmp', charge, reject='__main__.cod:11:19:', notes=(missing,))
    check('wrong-second-head', charge.replace('ByWeight,', 'ByVolume, ByWeight,').replace(
          'FreightOrder[T]', 'FreightOrder[T], ByVolume[T]'), reject='__main__.cod:11:19:', notes=(missing,))
    check('earlier-error', charge.replace('proc bill', 'proc broken() -> UInt64 { return false }\nproc bill'),
          reject='__main__.cod:12:19:', notes=('return expects UInt64, got bool', missing))
    check('later-error', charge + 'proc late() -> UInt64 { return false }\n',
          reject='__main__.cod:11:19:', notes=(missing, 'return expects UInt64, got bool'))
    for order in ['FreightOrder[T], ByWeight[T]', 'ByWeight[T], FreightOrder[T]']:
        for name, template, result in [('weigh', charge, 12), ('surcharge', fee, 3)]:
            check(name + '-' + order, template.replace('FreightOrder[T]', order),
                  f'{result}\n3\n', translate=True)

    # Even the constraint not used by the returned call is mandatory.
    shipping.write_text(shared_only.split('export knowhow FreightOrder[Parcel]')[0])
    demand = charge.replace('FreightOrder[T]', 'ByWeight[T], FreightOrder[T]')
    check('missing-second-proof', demand.split('    assert')[0] + '    behave @print(charge(a))\n}\nbill();\n',
          reject='__main__.cod:10:19:', notes=('no selected knowhow implementation',))
    shipping.write_text(whole)
    check('mandatory', charge, '12\n3\n', translate=True)
    check('mandatory-own', fee, '3\n3\n', translate=True)
    check('mandatory-and-explicit', demand, '12\n3\n', translate=True)
    check('one-way', fee.replace('FreightOrder[T]', 'ByWeight[T]'), reject='__main__.cod:11:19:',
          notes=('shipping.cod::FreightOrder::surcharge',))
    check('mandatory-renamed', charge.replace('ByWeight, FreightOrder', 'ByWeight as Mass, FreightOrder as Fee')
          .replace('ByWeight::', 'Mass::').replace('FreightOrder::', 'Fee::').replace('FreightOrder[T]', 'Fee[T]'),
          '12\n3\n', translate=True)
    check('mandatory-distinct', charge.replace('Parcel, ByWeight,', 'Parcel, ByVolume, ByWeight,')
          .replace('    assert Freight', '''    assert ByWeight::cmp(b, a) == LT
    assert ByVolume::cmp(b, a) == GT
    assert Freight'''), '12\n3\n', translate=True)
    check('no-added-selector', charge.replace('ByWeight::weigh', 'FreightOrder::weigh'), reject='__main__.cod:5:')
    shipping.write_text(whole.replace('∀[ByWeight[T]]', '∀[ByVolume[T]]'))
    check('unrelated-prerequisite', charge, reject='__main__.cod:11:19:', notes=(missing,))
    shipping.write_text(whole.replace('∀[ByWeight[T]]', '∀[ByWeight[Parcel]]'))
    check('wrong-binder', charge, reject='shipping.cod:34:36:')
    head, blocks = whole.split('export knowhow ByWeight[Parcel]')
    methods_before, child = blocks.split('export knowhow FreightOrder[T]')
    freight_head = 'export knowhow FreightOrder[T]' + child
    shipping.write_text(head + freight_head + 'export knowhow ByWeight[Parcel]' + methods_before)
    check('child-block-first', charge, '12\n3\n', translate=True)
    shipping.write_text(whole + freight_head.replace('FreightOrder', 'Invoice').replace(
        'surcharge', 'postage').replace('∀[ByWeight[T]]', '∀[FreightOrder[T]]'))
    check('two-edges', charge.replace('FreightOrder }', 'FreightOrder, Invoice }').replace(
        'FreightOrder[T]', 'Invoice[T]'), '12\n3\n', translate=True)

    only = whole.replace('    using ByWeight[T]::cmp\n', '').replace('export FreightOrder { cmp }\n', '')
    shipping.write_text(only)
    check('prerequisite-without-sharing', charge.replace('FreightOrder::cmp', 'ByWeight::cmp'),
          '12\n3\n', translate=True)
    check('no-added-comparison', charge, reject='__main__.cod:10:')
    before, rest = only.split('export knowhow ByWeight[Parcel]')
    provider, after = rest.split('export knowhow ByVolume[Parcel]')
    absent = before + 'export knowhow ByVolume[Parcel]' + after
    other = absent.replace('export data Parcel', 'data Cargo { mass:UInt64, volume:UInt64 }\nexport data Parcel')
    other += 'export knowhow ByWeight[Cargo]' + provider.replace('Parcel', 'Cargo')
    for label, text in [('missing', absent), ('different-argument', other)]:
        shipping.write_text(text)
        check(label + '-prerequisite', charge.split('proc bill')[0], reject='shipping.cod:',
              notes=('needs a unique implementation for this type',))
    for label, text in [('self', whole.replace('∀[ByWeight[T]]', '∀[FreightOrder[T]]')),
                        ('mutual', whole.replace('ByWeight[T] {', 'ByWeight[T] ∀[FreightOrder[T]] {'))]:
        shipping.write_text(text)
        check(label + '-cycle', charge.split('proc bill')[0], reject='circular knowhow head prerequisite')

    # Identical declarations in another module create a different
    # family. Reaching the first family through a facade does not.
    for filename in ['prices', 'other']:
        (home / (filename + '.cod')).write_text('export data Quote[T] { number:T }\n')
    (home / 'desk.cod').write_text('using "./prices.cod" Quote as Offer\nexport Offer;\n')
    member = source('Member')
    for name in ['Quote', 'Offer']:
        check('member-' + name, member.replace('make Offer', 'make ' + name), '19\n', translate=True)
    check('other-family', member.replace('make Offer', 'make Fee'), reject='__main__.cod:10:19:')
    boolean = member.replace('Quote[UInt64]', 'Quote[bool]').replace('return x.number', 'return 55:UInt64')
    check('other-argument', boolean, reject='__main__.cod:10:19:')
    check('boolean', boolean.replace('Offer[UInt64]', 'Offer[bool]').replace('19:UInt64', 'true'), '55\n',
          translate=True)

    # The visible call spelling and the defining declaration survive a
    # rejected actual, including a two-hop selection with another alias.
    (home / 'pricer.cod').write_text('using "./prices.cod" Quote\nexport ' +
                                    member.splitlines()[4] + '\n')
    call = ('using "./pricer.cod" price as cost\nusing "./other.cod" Quote as Offer\n'
            'using symbol "std:io" @print\n' + member[member.index('region Pool'):].replace('price(item)', 'cost(item)'))
    check('cost', call, reject='__main__.cod:8:19:', notes=('__main__.cod::cost resolves to ', 'pricer.cod::price', 'family UUID '))
    (home / 'relay.cod').write_text('using "./pricer.cod" price as quote\nexport quote;\n')
    check('relay-cost', call.replace('pricer.cod" price', 'relay.cod" quote'),
          reject='__main__.cod:8:19:', notes=('__main__.cod::cost resolves to ', 'pricer.cod::price', 'family UUID '))
    check('valid-cost', call.replace('other.cod', 'prices.cod'), '19\n')

    # Post-v0.7.0 Modules, Method identities in error reports. Same
    # spelling at the helper, different prerequisites and definitions.
    volume = shared_only.replace('ByVolume[T] {', '''ByVolume[T] {
    export proc weigh(x:const T in O) -> UInt64 ∀[const owner O]''').replace(
        'ByVolume[Parcel] {', '''ByVolume[Parcel] {
    export func weigh(x:const Parcel in O) -> UInt64 ∀[const owner O] { return x.volume }''')
    shipping.write_text(volume.replace('FreightOrder[T] {', 'FreightOrder[T] ∀[ByWeight[T]] {'))
    alias = source('WeightAlias')
    fees = source('Fees')
    bill = source('Bill')
    helper = home / 'fees.cod'
    (home / 'relay.cod').write_text("""using "./shipping.cod" { Parcel, ByWeight as Mass, ByVolume as Size, FreightOrder }
export Parcel;
export Mass;
export Size;
export FreightOrder;
""")
    for route in ['direct', 'relay']:
        def via_relay(text):
            if route == 'direct':
                return text
            return text.replace('shipping.cod', 'relay.cod').replace('ByVolume', 'Size').replace('ByWeight', 'Mass')
        for name, unit, caller, line, use in [
            ('local', '__main__.cod', via_relay(alias), 13, 5),
            ('cross', 'fees.cod', bill, 6, 3),
        ]:
            helper.write_text(via_relay(fees))
            check(route + '-' + name, caller, reject=f'__main__.cod:{line}:19:',
                  notes=(f'{unit}:{use}:12:', f'{unit}::Weight::weigh', 'shipping.cod::ByVolume::weigh'),
                  families=('Weight',))
        helper.write_text(via_relay(fees.replace('ByVolume', 'ByWeight')))
        check(route + '-mass', bill, '12\n', translate=True)
        helper.write_text(via_relay(fees.replace('Desk[T],', 'Desk[T], Weight[T],')))
        check(route + '-size', bill, '3\n', translate=True)

    # A single resolved graph lets us compare actual identities without
    # assuming that independent compilations share a UUID namespace.
    shipping.write_text(volume)
    repeated = ('using "./shipping.cod" { Parcel, ByWeight, ByVolume, ByVolume as Weight, FreightOrder as Desk }\n'
                'using symbol "std:io" @print\n')
    uses = ('ByVolume', 'Weight', 'ByWeight')
    for index, head in enumerate(uses):
        repeated += (fees.split('export ')[1].replace('Weight::', head + '::') +
                     bill[bill.index('proc bill'):bill.index('bill();')]).replace(
            'charge', 'charge' + str(index)).replace('bill', 'bill' + str(index))
    check('three-demands', repeated, reject='__main__.cod:8:19:', families=uses,
          notes=('__main__.cod:15:19: error:', '__main__.cod:22:19: error:', '__main__.cod:11:12: note:'))

    # v0.7.0 ModuleWorlds, One required quote and two callable overloads.
    # Run the two published blocks verbatim before adding observations.
    desk = home / 'prices.cod'
    offer = source('Offer')
    checkout = source('Checkout')
    desk.write_text(offer)
    check('published', checkout)
    observed = checkout.replace('    assert base', '''    behave @print(base)
    behave @print(express)
    behave @print(repeated)
    assert base''') + '''
using symbol "std:io" @print
proc run() -> void {
    const ref item = make Parcel { mass <- 3:UInt64 }
    checkDesk(item)
}
run();
'''
    standard = '17\n23\n23\n'
    check('observed', observed, standard, translate=True)
    check('qualified-only', observed.replace(' { quote as price }', '').replace('price(p,', 'Quoted::quote(p,'),
          standard, translate=True)
    check('alias-only', observed.replace('Quoted::quote', 'price'), standard, translate=True)
    (home / 'relay.cod').write_text('using "./prices.cod" { Parcel, Quoted as Desk }\nexport Parcel;\nexport Desk;\n')
    check('reexport', observed.replace('prices.cod', 'relay.cod').replace('Quoted', 'Desk'), standard, translate=True)
    # Keep the checkout using the published defaults. The launcher
    # explicitly imports Parcel for the braced construction.
    helper.write_text(checkout.replace(' { Parcel, Quoted { quote as price } }', '').replace(
        'price(p,', 'quote(p,').replace('proc checkDesk', 'export proc checkDesk'))
    check('defaults', 'using "./prices.cod" Parcel\nusing "./fees.cod" checkDesk\n' +
          observed[observed.index('proc run'):], translate=True)
    tier = observed.replace('quote(item)', 'quote(item, 6:UInt64)').replace('base == 17', 'base == 23')
    check('generic-tier', tier, reject='__main__.cod:8:17:',
          notes=('__main__.cod::Quoted::quote', 'prices.cod::quote', 'family UUID '))
    check('alias-tier', tier.replace('Quoted::quote(item', 'price(item'), reject='__main__.cod:8:17:',
          notes=('__main__.cod::price', 'prices.cod::quote', 'family UUID '))
    qualified = 'Quoted::quote(p, 6:UInt64)'
    short = 'price(p, 6:UInt64)'
    unary = observed.replace(qualified, 'Quoted::quote(p)').replace(short, 'price(p)').replace('== 23', '== 17')
    base_only = '17\n' * 3
    first = offer.index('export func quote')
    second = offer.index('func quote(item:const Parcel in O,')
    head = offer.index('export knowhow')
    one = offer[:second] + offer[head:]
    desk.write_text(one)
    check('unary', unary, base_only, translate=True)
    check('missing-qualified', observed.replace(short, 'base'), reject='__main__.cod:9:20:')
    check('missing-alias', observed.replace(qualified, 'base'), reject='__main__.cod:10:21:')
    check('missing-both', observed, reject='__main__.cod:9:20:',
          notes=('__main__.cod:10:21: error:', '__main__.cod::Quoted::quote', '__main__.cod::price'))
    desk.write_text(offer[:first] + 'export ' + offer[second:head] + offer[first+7:second] + offer[head:])
    check('tier-first', observed, standard, translate=True)
    idle = checkout.split('proc checkout')[0]
    minimum = next(line for line in offer.splitlines() if 'using proc' in line)
    extra = minimum.replace('in O)', 'in O, tier:UInt64)')
    both = offer.replace(minimum, minimum + '\n' + extra)
    for label, invalid in [
        ('no-unary', offer[:first] + 'export ' + offer[second:]),
        ('no-second', one.replace(minimum, minimum + '\n' + extra)),
        ('label', offer.replace(minimum, minimum.replace('item:', 'paid:'))),
        ('access', offer.replace(minimum, minimum.replace('const T', 'T'))),
        ('result', offer.replace(minimum, minimum.replace('UInt64', 'bool'))),
        ('proc-for-func', offer.replace('export func quote', 'export proc quote').replace('using proc', 'using func')),
        ('wrong-tier', both.replace(extra, extra.replace('tier:UInt64', 'tier:bool'))),
    ]:
        desk.write_text(invalid)
        check('idle-' + label, idle, reject='this implementation needs one compatible overload',
              notes=('prices.cod::quote resolves to ', 'family UUID '))
    desk.write_text(offer.replace('using proc quote', 'using proc missing'))
    check('absent-name', idle, reject='prices.cod:16:23:')
    desk.write_text(offer.replace('export knowhow Quoted[Parcel] {}', ''))
    check('absent-block', observed, reject='__main__.cod:8:17:')
    desk.write_text(offer.replace('Quoted[Parcel] {}', '''Quoted[Parcel] {
    func quote(item:const Parcel in O) -> UInt64 ∀[const owner O] { return 0:UInt64 }
}'''))
    check('replacement', idle, reject='prices.cod:20:')
    desk.write_text(offer.replace('export using proc', 'using proc').replace('Quoted { quote }', 'Quoted'))
    check('private', idle, reject='__main__.cod:1:41:')
    desk.write_text(both)
    check('two-requirements', tier, '23\n' * 3, translate=True)
    check('two-alias', tier.replace('Quoted::quote(item', 'price(item'), '23\n' * 3)
    desk.write_text(offer.replace('using proc', 'using func'))
    check('require-function', observed, standard, translate=True)
    third = '''func quote(item:const Parcel in O, tier:bool) -> UInt64 ∀[const owner O] {
    return if (tier) { 33:UInt64 } else { 34:UInt64 }
}

'''
    desk.write_text(both.replace('export knowhow Quoted[T]', third + 'export knowhow Quoted[T]'))
    check('concrete-extra', tier.replace(short, 'price(p, true)').replace('repeated == 23', 'repeated == 33'),
          '23\n23\n33\n')
    check('extra-unproved', tier.replace('item, 6:UInt64', 'item, true').replace('base == 23', 'base == 33'),
          reject='__main__.cod:8:17:')

    # The tier procedure contributes to the whole family. Use only the
    # unary signature in each negative so the need cannot come from a tier call.
    desk.write_text(offer.replace('export data Parcel', 'export val symbol @fee:UInt64;\nexport data Parcel')
                    .replace('\nfunc quote', '\nproc quote').replace(' + tier', ' + tier + @fee'))
    just_base = unary.replace('val express <- Quoted::quote(p)', 'val express <- base').replace(
        'val repeated <- price(p)', 'val repeated <- base')

    def supply(text):
        return text.replace('proc checkout', 'using symbol "./prices.cod" @fee;\nproc checkout').replace(
            'checkDesk(item)', 'effect @fee <- 4:UInt64\n    checkDesk(item)')

    for path in ['checkout', 'Quoted::quote', 'price']:
        one_call = just_base.replace('checkout(p)', path + '(p)')
        check('uncovered-' + path, one_call, reject='prices.cod::@fee')
        check('covered-' + path, supply(one_call), base_only)
    check('tier-fee', supply(observed.replace('== 23', '== 27')), '17\n27\n27\n', translate=True)
