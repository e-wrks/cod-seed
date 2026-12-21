"""v0.7.1 Source, Numeric inference and text literals. Run from the staged root."""
from pathlib import Path
import subprocess
import sys
import tempfile


def invoke(*args, error=None, result=None):
    p = subprocess.run(args, capture_output=True, text=True)
    if error:
        assert p.returncode in (1, 2) and error in p.stderr and not p.stdout, (args, p)
    else:
        assert not p.returncode, (args, p)
        if result is not None:
            assert p.stdout.split() == [str(x) for x in result], (args, result, p.stdout)


def test(body, expected=None, failure='ambiguous ordinary method selection'):
    global count
    source.write_text(body)
    error = None if expected else failure
    if tool.endswith('cod-seed'):
        invoke(tool, '--translate', source, '--emit-llvm', tmp/'test.ll',
               error=None if expected else 'ambiguous methods for')
        if expected:
            invoke('.deps/llvm/bin/clang', tmp/'test.ll', 'build/lib/libcod-runtime.a', '-o', tmp/'app')
            invoke(tmp/'app', result=expected)
    else:
        invoke(tool, '--check-declarations', source, error=error)
        with tempfile.TemporaryDirectory(dir=tmp) as d:
            invoke(tool, '--emit-c-provider', source, d, error=error)
            assert {p.name for p in Path(d).iterdir()} == (
                {'cod_providers.h', 'cod_providers.c'} if expected else set())
            for mode, path in [([], Path(d)/'app.o'), (['--emit-bc'], Path(d)/'app.bc')]:
                invoke(tool, *mode, source, path, error=error)
                if error:
                    assert not path.exists()
                else:
                    assert path.stat().st_size > 0
        invoke(tool, '--run', source, result=expected, error=error)
    count += 1


def compare():
    header = 'using symbol "std:io" @print;\n'
    context = 'default Float32;\n'
    value = 16777217
    test(Path(__file__).with_name('__main__.cod').read_text(), [value]*12 + [value-1]*3)
    price = 'func price(n:Float64) -> UInt64 { return n:UInt64 }\n'
    call = 'behave @print(price(16777217.0));\n'
    test(header + context + price + call, [value])
    test(header + price + call, [value])
    (tmp/'Prices.cod').write_text('export ' + price)
    test(header + context + 'using "./Prices.cod" price as cost;\n' + call.replace('price', 'cost'), [value])

    def method(kind, outcome):
        return f'func pick(n:{kind}) -> UInt64 {{ return {outcome}:UInt64 }}\n'

    def use(arg):
        return f'behave @print(pick({arg}));\n'

    test(header + method('Float32', 32) + use('0.1'), [32])
    if not tool.endswith('cod-seed'):
        narrow = header + method('Float32', 32)
        test(narrow + use('16777217'), failure='integer literal is outside')
        test(narrow + use('1e50'), failure='floating literal is outside')
    for reverse in (False, True):
        def pair(a, b):
            return b+a if reverse else a+b

        floats = pair(method('Float32', 32), method('Float64', 64))
        for directive in ['', context, 'default Float64;\n']:
            test(header + directive + floats + use('0.1'))
        test(header + floats + use('16777217.0'))
        test(header + floats + use('16777217'), [64])
        test(header + floats + use('1e50'), [64])
        test(header + context + floats + use('16777217') + use('7.0:Float32') + use('7.0:Float64'),
             [64, 32, 64])
        (tmp/'Prices.cod').write_text(floats.replace('func pick', 'export func pick'))
        imported = header + context + 'using "./Prices.cod" pick as quote;\n'
        test(imported + use('0.1').replace('pick', 'quote'))
        test(imported + use('16777217').replace('pick', 'quote'), [64])
        for integer, real in [('UInt8', 'Float32'), ('UInt64', 'Float64')]:
            mixed = pair(method(integer, 1), method(real, 2))
            test(header + mixed + use('7'))
            if integer == 'UInt64':
                test(header + mixed + use('9007199254740993'), [1])


def tails():
    header = 'using symbol "std:io" @print;\n'
    context = 'default Float32;\n'
    call = 'behave @print(price():UInt64);\n'

    def price(kind, body):
        return f'func price() -> {kind} {{ {body} }}\n'

    exact = 16777217
    for body in ['16777217.0', '((16777217.0))', 'val k <- 3:UInt8; 16777217.0',
                 'return 16777217.0', '16777217.0:Float64', '16777217']:
        test(header + context + price('Float64', body) + call, [exact])
    test(header + price('Float64', '16777217.0') + call, [exact])
    (tmp/'Prices.cod').write_text(context + 'export ' + price('Float64', '16777217.0'))
    test(header + 'using "./Prices.cod" price as cost;\n' + call.replace('price', 'cost'), [exact])
    for body in ['16777217.0:Float32', 'val p <- 16777217.0; p', '{{ 16777217.0 }}']:
        test(header + context + price('Float64', body) + call, [exact-1])

    for prefix in ['', 'return ']:
        for kind, literal in [('UInt8', '42'), ('UInt8', '-0'), ('UInt64', '18446744073709551615')]:
            test(header + price(kind, prefix + literal) + call, [int(literal)])
        if not tool.endswith('cod-seed'):
            for literal in ['256', '-1']:
                test(header + price('UInt8', prefix + literal) + call, failure='integer literal is outside')
            test(header + price('UInt8', prefix + '1.0') + call, failure='code 2)')
            test(header + price('UInt8', prefix + '42:UInt64') + call, failure='code 10)')

    test(header + price('UInt8', 'defer { }; 42') + call, [42])
    test(header + 'proc pass() -> void { 42 }\npass(); behave @print(7:UInt64);\n', [7])
    brand = header + 'type Cost =: UInt64\n'
    test(brand + price('Cost', '42:Cost') + call, [42])
    if not tool.endswith('cod-seed'):
        test(brand + price('Cost', '42') + call, failure='code 10)')
        test(header + price('void', '42') + 'price();\n', failure='code 17)')


for tool in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        source = tmp/'__main__.cod'
        count = 0
        compare()
        tails()
        print(Path(tool).name, count, 'numeric contexts matched')
