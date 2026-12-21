#!/usr/bin/env python3
"""Fixed-member arguments and region options, one checked driver per run."""
from pathlib import Path
from tempfile import TemporaryDirectory

from check import BUILD, DRIVER, check, edit, invoke, read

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
    check(home, 'PlainLabel', edit(plain, '(41)', '(41 -> x)'), [41])
    check(home, 'PlainWiden', edit(plain, '(41)', '(41:UInt8)'), [41])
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
    check(home, 'Narrow', edit(small, '255', '41:UInt64 -> x'), errors=MISMATCH)
    single = edit(edit(item, 'UInt64](41)', 'Float32](16777216)'), '    behave @print(saved.n)\n', '')
    check(home, 'Binary32', single, [])
    check(home, 'RoundedDecimal', edit(single, '16777216', '1.1'), [])
    check(home, 'InexactInteger', edit(single, '16777216', '16777217'), errors=MISMATCH)
    brand = edit(item, 'region Area', 'type Meter =: UInt64\nregion Area')
    measure = edit(edit(brand, 'Item[UInt64]', 'Item[Meter]'), 'saved.n)', 'saved.n:UInt64)')
    check(home, 'ExplicitBrand', edit(measure, '(41)', '(41:Meter)'), [41])
    check(home, 'BareBrand', measure, errors=MISMATCH)
    check(home, 'EraseBrand', edit(brand, '(41)', '(41:Meter)'), errors=MISMATCH)
    check(home, 'WidenBrand', edit(edit(brand, '=: UInt64', '=: UInt8'), '(41)', '(41:Meter -> x)'),
          errors=MISMATCH)
    check(home, 'IntroduceBrand', edit(measure, '(41)', '(41:UInt8 -> x)'), errors=MISMATCH)
    for option, n in [('capacity_hint', 8192), ('max_backing_size', 8192), ('ptr_bits', 32)]:
        check(home, option, edit(plain, 'make region {}', f'make region({n} -> {option}) {{}}'), [41])


def unary(home):
    later = 'proc later() -> UInt64 { return false }\n'
    wrong_label = 'no parameter with this label'
    renamed = edit(edit(read('LiteralItem.cod'), '(x:T)', '(cost:T)'), 'n <- x', 'n <- cost')
    check(home, 'Rename', edit(renamed, '(41)', '((41) -> cost)'), [41])
    check(home, 'OldLabel', edit(renamed, '(41)', '(41 -> x)'), errors=(wrong_label,))
    check(home, 'ValidThenLater', read('LiteralItem.cod') + later,
          errors=(':11:33: error:', 'return expects UInt64, got bool'))
    for name, label, field, result in [('Item', 'x', 'n', [41]), ('Pure', 'item', 'value', [])]:
        code = read(f'Literal{name}.cod')
        check(home, name + 'Label', edit(code, '(41)', f'(41 -> {label})'), result)
        check(home, name + 'TypedLabel', edit(code, '(41)', f'(41:UInt64 -> {label})'), result)
        check(home, name + 'Widen', edit(code, '(41)', '(41:UInt8)'), result)
        local = edit(code, '    const ref saved', '    val byte <- 41:UInt8\n    const ref saved')
        check(home, name + 'Local', edit(local, '(41)', '(byte)'), result)
        check(home, name + 'LocalLabel', edit(local, '(41)', f'(byte -> {label})'), result)
        check(home, name + 'Field', edit(code, '(41)', f'(41 -> {field})') + later,
              errors=(wrong_label, 'return expects UInt64, got bool'))
        check(home, name + 'WrongType', edit(code, '(41)', f'(41:Int64 -> {label})'), errors=MISMATCH)
        check(home, name + 'Later', edit(code, '(41)', '(-1)') + later,
              errors=('code 2', 'return expects UInt64, got bool', 'coverage incomplete'))

    # The constructor invalidates saved. Skip the dependent read and
    # spend the remaining budget on a different declaration.
    for maximum in (1, 2):
        result = invoke([DRIVER, '--check-declarations', '--max-diagnostics', str(maximum), home / 'ItemLater.cod'])
        assert result.returncode == 8 and not result.stdout, result
        assert result.stderr.count(':7:23: error:') == 1 and 'code 2' in result.stderr, result
        assert result.stderr.count(':11:33: error:') == maximum - 1, result
        assert f'diagnostic limit {maximum} reached' in result.stderr, result
        print('ItemLater budget', maximum)


def selection(home):
    pair = read('LiteralSelect.cod')
    first, second = (line for line in pair.splitlines() if line.startswith('func Item('))
    for order, source in [('Forward', pair), ('Reverse', edit(pair, first + '\n' + second, second + '\n' + first))]:
        check(home, order + 'Byte', source, [41])
        check(home, order + 'Widen', edit(source, '(41, 53,', '(41:UInt8, 53,'), [41])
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
    unary(home)
    selection(home)
    options(home)
