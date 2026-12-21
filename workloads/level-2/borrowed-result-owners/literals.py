#!/usr/bin/env python3
"""CoD v0.7.0 fixed-member literal context and region options, one checked driver per run."""
from pathlib import Path
from tempfile import TemporaryDirectory

from check import BUILD, check, edit, invoke, read

MAX = 2**64 - 1
MISMATCH = ('code 2',)


def constructors(home):
    pure = read('LiteralPure.cod')
    item = read('LiteralItem.cod')
    plain = item.replace('Item[T]', 'Item').replace('Item[UInt64]', 'Item').replace('n:T', 'n:UInt64')
    plain = edit(plain, '(x:T) -> ref Item in O ∀[bits T, owner O]', '(x:UInt64)')
    for label, code in [('Pure', pure), ('Item', item), ('Plain', plain)]:
        for name, literal, expected in [('Bare', '41', 41), ('Zero', '0', 0), ('Max', str(MAX), MAX),
                                        ('Typed', f'{MAX}:UInt64', MAX), ('Grouped', '(41)', 41)]:
            check(home, label + name, edit(code, '(41)', f'({literal})'), [] if label == 'Pure' else [expected])
        for name, literal in [('Negative', '-1'), ('Signed', '41:Int64')]:
            errors = ('outside the selected scalar',) if label == 'Plain' and literal == '-1' else MISMATCH
            check(home, label + name, edit(code, '(41)', f'({literal})'), errors=errors)
    earlier = edit(item, 'proc demo', 'proc broken() -> UInt64 { return false }\nproc demo')
    check(home, 'BothErrors', edit(earlier, '(41)', '(-1)'),
          errors=('return expects UInt64, got bool', '8:23:', 'code 2', 'diagnostic coverage incomplete'))
    check(home, 'Overflow', edit(item, '(41)', f'({MAX+1})'), errors=('source read failed',))
    check(home, 'NegativeZero', edit(item, '(41)', '(-0)'), [0])
    check(home, 'SignedPure', edit(pure, 'val UInt64', 'val Int64'), [])
    check(home, 'FixedDefault', 'default UInt8;\n' + edit(item, '(41)', '(1024)'), [1024])
    small = edit(edit(item, 'UInt64](41)', 'UInt8](255)'), 'saved.n)', 'saved.n:UInt64)')
    check(home, 'Byte', small, [255])
    check(home, 'PastByte', edit(small, '255', '256'), errors=MISMATCH)
    single = edit(edit(item, 'UInt64](41)', 'Float32](16777216)'), '    behave @print(saved.n)\n', '')
    check(home, 'Binary32', single, [])
    check(home, 'RoundedDecimal', edit(single, '16777216', '1.1'), [])
    check(home, 'InexactInteger', edit(single, '16777216', '16777217'), errors=MISMATCH)
    brand = edit(item, 'region Area', 'type Meter =: UInt64\nregion Area')
    measure = edit(edit(brand, 'Item[UInt64]', 'Item[Meter]'), 'saved.n)', 'saved.n:UInt64)')
    check(home, 'ExplicitBrand', edit(measure, '(41)', '(41:Meter)'), [41])
    check(home, 'BareBrand', measure, errors=MISMATCH)
    check(home, 'EraseBrand', edit(brand, '(41)', '(41:Meter)'), errors=MISMATCH)
    for option, n in [('capacity_hint', 8192), ('max_backing_size', 8192), ('ptr_bits', 32)]:
        check(home, option, edit(plain, 'make region {}', f'make region({n} -> {option}) {{}}'), [41])


def selection(home):
    pair = read('LiteralSelect.cod')
    first, second = (line for line in pair.splitlines() if line.startswith('func Item('))
    for order, source in [('Forward', pair), ('Reverse', edit(pair, first + '\n' + second, second + '\n' + first))]:
        check(home, order + 'Byte', source, [41])
        check(home, order + 'Wide', edit(source, '7:UInt8', '7:UInt64'), [53])
        check(home, order + 'Fit', edit(source, '7:UInt8', '256'), [53])
        check(home, order + 'Tie', edit(source, '7:UInt8', '7'), errors=('ambiguous ordinary method selection',))
        separate = edit(source, '    const ref saved', '    val tag <- 7\n    const ref saved')
        check(home, order + 'Default', edit(separate, '7:UInt8', 'tag'), [41])


def trusted(home, name, source, expected):
    # Valid source only. The translated entry uses the matching provider and runtime.
    folder = home / ('seed' + name)
    folder.mkdir()
    main = folder / '__main__.cod'
    main.write_text(source)
    ir = folder / 'main.ll'
    exe = folder / 'caller'
    for command in ([BUILD / 'bin/cod-seed', '--translate', main, '--emit-llvm', ir, '--emit-c-provider', folder],
                    [BUILD / 'bin/clang', ir, folder / 'cod_providers.c', BUILD / 'lib/libcod-runtime.a', '-o', exe]):
        result = invoke(command)
        assert result.returncode == 0, result
    result = invoke([exe])
    assert result.returncode == 0 and not result.stderr and result.stdout.splitlines() == list(map(str, expected)), result
    print(name, 'trusted link')


def options(home):
    ordered = read('RegionOptions.cod')
    bad = edit(ordered, 'mark(2:UInt64, width)', '17')
    fixed = edit(edit(edit(bad, '17 ->', '32 ->'), 'mark(1:UInt64, 8192:UInt64)', '8192'),
                 'mark(3:UInt64, 4096:UInt64)', '4096')
    for name, source, output in [('Ordered', ordered, [1, 2, 3, 4, 41, 1, 2, 9, 1, 2, 3, 4, 41]),
                                 ('Literal', fixed, [4, 41] * 3), ('Invalid', bad, [1, 9] * 3)]:
        check(home, name, source, output)
        trusted(home, name, source, output)
    check(home, 'GroupedWidth', edit(bad, '17 ->', '(64) ->'), [1, 3, 4, 41] * 3)
    check(home, 'WideWidth', edit(bad, '17 ->', f'{MAX} ->'), [1, 9] * 3)
    check(home, 'ZeroWidth', edit(bad, '17 ->', '0 ->'), [1, 9] * 3)
    check(home, 'SignedWidth', edit(bad, '17 ->', '32:Int64 ->'), errors=MISMATCH)
    check(home, 'NegativeWidth', edit(bad, '17 ->', '-1 ->'), errors=('outside the selected scalar',))
    check(home, 'Duplicate', edit(fixed, 'ptr_bits', 'capacity_hint'), errors=('duplicate region construction option',))
    check(home, 'Unknown', edit(fixed, 'ptr_bits', 'unknown'), errors=('expected a region option',))


with TemporaryDirectory() as directory:
    home = Path(directory)
    constructors(home)
    selection(home)
    options(home)
