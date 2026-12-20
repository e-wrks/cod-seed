#!/usr/bin/env python3
"""v0.7.0 Modules, declaration identity. Use one regular booter per run."""
from pathlib import Path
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


def check(name, text, expected='', reject=None, translate=False, notes=()):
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
