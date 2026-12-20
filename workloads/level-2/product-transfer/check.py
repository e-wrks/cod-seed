"""Check each product operation before observing its live destination."""
from pathlib import Path
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
build = Path(sys.argv[1]).resolve()
compiler = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else build / 'bin/cod-booter'


def check(source, expected=None, *, trusted=False, error=None, definitions=None, observe=None):
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        client = work / '__main__.cod'
        client.write_text(source)
        if definitions:
            (work / 'Fields.cod').write_text(definitions)
        providers = work / 'providers'
        providers.mkdir()
        for mode in ('--check-declarations', '--emit-c-provider', '--run'):
            target = [providers] if mode == '--emit-c-provider' else []
            result = subprocess.run([compiler, mode, client, *target], capture_output=True, text=True)
            if error:
                assert 0 < result.returncode < 126 and error in result.stderr, result
                assert not result.stdout and not list(providers.iterdir()), result
            else:
                assert not result.returncode and not result.stderr, result
                assert result.stdout.split() == (expected.split() if mode == '--run' else []), result
                if mode == '--emit-c-provider':
                    for ext in ('h', 'c'):
                        assert (providers / f'cod_providers.{ext}').stat().st_size
        if observe:
            obj = work / 'main.o'
            exe = work / 'observed'
            observer, symbol, event = observe
            subprocess.run([compiler, client, obj], check=True)
            subprocess.run([build / 'bin/clang', '-O1', '-Wl,--gc-sections', f'-Wl,--wrap={symbol}',
                            '-DTRACE_MOVES', observer, obj, build / 'lib/libcod-runtime.a', '-o', exe], check=True)
            ran = subprocess.run([exe], capture_output=True, text=True, check=True)
            assert ran.stdout.split() == expected.split(), ran
            events = ran.stderr.splitlines()
            assert events == [event] * len(events) and events, ran
            if event == 'ctor':
                assert len(events) == 2, ran
            print(event, len(events))
        if trusted:
            ir = work / 'main.ll'
            subprocess.run([build / 'bin/cod-seed', '--translate', client, '--emit-llvm', ir], check=True)
            exe = work / 'linked'
            subprocess.run([build / 'bin/clang', '-O1', ir, build / 'lib/libcod-runtime.a', '-o', exe], check=True)
            assert subprocess.check_output([exe], text=True).split() == expected.split()


bits = (here / 'Payload.cod').read_text()
check(bits, '41 43 41 43', trusted=True)
check(bits.replace('    dst <- src', '    assert (dst <- src).full.first == 41:UInt64'),
      '41 43 41 43', trusted=True)
check(bits.replace('dst:Node', 'dst:const Node'), error=':8:5: error:')
check(bits.replace('    dst <- src', '    dst <- src.full'), error='does not match the required type')
check(bits.replace('print(dst.full.first)', 'print(dst.full.first);').replace(
    '    dst <- src', '    (dst <- src).tag <- 97:UInt8'), error='writable place')
print('Nested payload, live destination, readonly use and incompatible input checked')
check(bits.replace('    dst <- src', '''    const ref saved = (dst <- src)
    dst.full.first <- 52:UInt64
    assert saved.full.first == 52:UInt64'''), '41 43 41 43', trusted=True)

through = (here / 'Through.cod').read_text()
for source in (through, through.replace('ref left:', 'const ref left:')):
    check(source, '20 20 20 20 ' * 2)
check(through.replace('ref left:Tag', 'ref left:const Tag'), error='writable place')

# A pointer is checked even if the fixture happens to supply a target.
pointer = through.replace('ref left:', 'ptr left:').replace('ref right:', 'ptr right:')
pointer = pointer[:pointer.index('    assert dst.left')] + pointer[pointer.index('    behave @print(a.code)'):]
check(pointer, error='must be caught or declared')
caught = 'using "std:exceptions" NullPointerException\n' + pointer.replace(
    '    dst <- src', '    try { (dst <- src):void } catch (e:const NullPointerException) { behave @print(71) };')
check(caught, '20 20 ' * 2)
check(caught.replace('left = a', 'left = null').replace('left = b', 'left = null'), '71 10 20 ' * 2)
check(caught.replace('right = a', 'right = null'), '71 20 20 ' * 2)
print('Crossed aliases, fixed slots, readonly rejection and checked nulls matched')

policy = (here / 'Policy.cod').read_text()
check(policy, '41 43')
marked = 'transfer Range { last, first }'
for spelling in ('transfer Missing { first }', 'transfer Range { absent }',
                 'transfer Range { first, first }', marked + '\n' + marked,
                 'transfer Range { size }', 'transfer Range { }', 'transfer Range { first.code }'):
    check(policy.replace(marked, spelling), error=': error:')
print('Contextual transfer, local field selection and rejected policies checked')

# Identical records, but a declared edge policy now replaces each binding.
mapped = through.replace('region Store', 'transfer Pair { right, left }\nregion Store').replace(
    'dst.left is a && dst.right is b', 'dst.left is not dst.right')
check(mapped, '20 10 10 20 ' * 2)
fields = mapped[mapped.index('data Tag'):mapped.index('region Store')]
check(mapped.replace(fields, 'using "./Fields.cod" { Tag, Pair as Both }\n').replace('make Pair', 'make Both'),
      '20 10 10 20 ' * 2, definitions=fields.replace('data ', 'export data '))
check(mapped.replace('ref left:', 'const ref left:'), error='writable place')
paths = (here / 'Paths.cod').read_text()
check(paths.replace('owner D,', 'const owner D,'), error='allocation access')
check(paths, '41 ' * 8)
check(paths.replace('next = a', 'next = null').replace('out.last.next is out.first', 'out.last.next is null'),
      '41 ' * 8)
check(paths.replace('last = b', 'last = a').replace('        a.next = b\n', '')
      .replace('first is not out.last', 'first is out.last').replace('first.next is out.last', 'first.next is null')
      .replace('last.next is out.first', 'last.next is null'), '41 ' * 8)
print('Both old topologies, opposite widths, crossed aliases, shared child, distinct children and cycle matched')

tags = (here / 'Tags.cod').read_text()
check(tags, '41 ' * 4)
check(tags.replace('{ code <- raw', '{ own region trace:Pool <- make region(1234:UInt64 -> capacity_hint) {}; code <- raw'),
      '41 ' * 4, observe=(here / 'observe.c', 'cod_lang_graph_region_acquire', 'ctor'))
chain = (here / 'Chain.cod').read_text()
move = here.parents[1] / 'level-3/fixity-expressions/observe_move.c'
check(chain, '600 600', observe=(move, 'mremap', 'move'))
check(chain.replace('601:UInt64', '2:UInt64').replace('out <- first', 'out <- end')
      .replace('end.next = first', 'end.next = end').replace('visit(out, out, 600)', 'assert out.next is out'), '0 0')
limited = 'using "std:exceptions" RegionCapacityExceededError\n' + chain.replace(
    'width -> ptr_bits', 'width -> ptr_bits, 8192:UInt64 -> max_backing_size').replace(
    '        out <- first', '''        try { (out <- first):void }
        catch (error:const RegionCapacityExceededError) { behave @print(71) }''').replace(
    'visit(out, out, 600)', 'assert out.next is null')
check(limited, '71 0 71 0')
print('Ctor trace, root back edge, 601 live selections after source close and failed reservation checked')
