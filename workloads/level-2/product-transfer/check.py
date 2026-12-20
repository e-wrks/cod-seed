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
            assert events and all(e in (event if isinstance(event, tuple) else (event,)) for e in events), ran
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

components = (here / 'Components.cod').read_text()
normal = '40 88 42 88 41 43 40 88 0 88 99 41 8'
check(components, normal)
check(components.replace('40:UInt64', '0:UInt64'), '0 88 99 7 8 ' * 2)
check(components.replace('1:UInt64', '7:UInt64'), '40 88 42 88 47 49 40 88 0 88 99 47 8')
check(components.replace('in s {', 'in d {').replace('left = a; right = b', 'left = y; right = x'),
      '8 88 9 88 9 10 ' * 2)
check(components.replace('data Tag', 'array Bytes[UInt64]:UInt8\ndata Tag')
      .replace('    dst.code <-', '    const ref growth = make Bytes(1048576:UInt64, 5:UInt8) in D\n    dst.code <-'),
      normal, observe=(move, 'mremap', ('move', 'large move')))
for call in ('x <- a', '(<-)(x, a)'):
    check(components.replace('out <- input', call), '40 88 41 8 ' * 2)
check(components.replace('    effect @fee <- 1:UInt64\n', ''), error='supply is unproved')
check(components.replace('    try { (out <- input):void }\n'
                         '    catch (error:const NullPointerException) { behave @print(99) };',
                         '    out <- input'), error='must be caught or declared')
other = 'proc (<-)(x:Tag in A, y:const Tag in B) -> void ∀[owner A, const owner B] { x.code <- 0:UInt64 }\n'
check(components.replace('proc test', other + 'proc test'), error="duplicate signature")
check(components.replace('proc test', 'data Other { code:UInt64 }\n' + other.replace('Tag', 'Other') + 'proc test'),
      normal)
ops = '''export data Tag { code:UInt64 }
export proc (<-)(dst:Tag in D, src:const Tag in S) -> void ∀[owner D, const owner S] {
    dst.code <- src.code + 1
}
'''
client = '''using symbol "std:io" @print
using "./Fields.cod" { Tag, (<-) as assign }
region Pool {}
proc main() -> void {
    own region d:Pool <- make region {}
    const ref dst = make Tag in d { code <- 10:UInt64 }
    const ref src = make Tag in d { code <- 40:UInt64 };
    assign(dst, src)
    behave @print(dst.code)
}
main();
'''
check(client, '41', definitions=ops)
check(client.replace(' as assign', '').replace('assign(dst', '(<-)(dst'), '41', definitions=ops)
print('Selected methods, explicit and renamed calls, order, failure, cleanup and symbol obligations matched')

rings = (here / 'Rings.cod').read_text()
check(rings, '41 42 ' * 2)
check(rings.replace('root <- a', 'root <- b'), '42 41 ' * 2)
check(rings.replace('ref a:Link, b:Link', 'ref a:Link in s, b:Link in s'), '41 42 ' * 2)
for old, new, failure in (
        ('a.key <- 41:UInt64', 'a.key <- b.key', 'joint initialization'),
        ('a.next = b', 'root.next = b', 'joint initialization'),
        ('a.next = b', 'behave @print(a.key)\n            a.next = b', 'joint initialization'),
        ('a.next = b', '', 'uninitialized field'),
        ('a.next = b', 'a.next = b\n            a.next = b', 'already initialized'),
        ('b = make Link in s', 'b = make Link in d', 'owner disagrees'),
        ('b = make Link in s', 'a = make Link in s', 'ref groups'),
        ('a.next = b', 'a = make Link in s\n            a.next = b', 'ref groups')):
    check(rings.replace(old, new), error=failure)
bounded = 'using "std:exceptions" RegionCapacityExceededError\n' + rings.replace(
    'width -> ptr_bits', 'width -> ptr_bits, 48:UInt64 -> max_backing_size').replace(
    '        root <- a', '''        try { (root <- a):void }
        catch (e:const RegionCapacityExceededError) { behave @print(73) }''').replace(
    '    assert root.next is not root', '    assert root.next is root').replace(
    'run(32); run(64)', 'run(64)')
check(bounded, '73 7 7')
print('Required edges, joint writes, premature reads, owner mismatch and failed child publication checked')
collision = rings.replace('region Pool {}', '''region Pool {}
proc (<-)(dst:Link in D, src:const Link in S) -> void ∀[owner D, const owner S] {
    dst.key <- src.key
}''')
check(collision, error="duplicate signature")

session = (here / 'Session.cod').read_text()
check(session, '12 88 13 41')
check(session.replace('        @transfer.register(src, dst)', """        @transfer.register(src, dst)
        for (i in 0:UInt64 .. 800:UInt64) {{
            const ref temp = make Link in D { key <- i; next = dst }
        }}"""), '12 88 13 41', observe=(move, 'mremap', 'move'))
check(session.replace('var @transfer', 'var @transfer as @pairs').replace(
    '@transfer.', '@pairs.').replace('x <- a', '(<-)(x, a)'), '12 88 13 41')
successful = session.replace('30:UInt64) { fail()', '31:UInt64) { fail()')
check(successful.replace('        @transfer.register(src, dst)\n', ''), '12 12 41')
check(successful.replace('(x <- a):void', '(x <- a):void; (x <- a):void'), '12 12 12 12 41')
check(successful.replace('const ref copy = make Link in D { key <- 19:UInt64; next = dst }', '''own region third:Pool <- make region {}
            ref copy:Link, {
                copy = make Link in third
                copy.key <- 19:UInt64
                copy.next = copy
            }'''), '13 13 41')
check(successful.replace('        @transfer.register(src, dst)', '''        if (src.key == 30:UInt64) { fail() }'''), '88 13 41')
check(session.replace('register(src, dst)', 'register(src, src)'), error='required type')
check(session.replace('lookup(src)', 'lookup(dst)'), error='owner equality')
print('Written transfer, implicit root, nested destination, child success and rollback on body and cleanup failure matched')
# A registration conflicts in either direction. The catch still sees
# the implicit root, and the child's key is still absent.
check(session.replace('copy <- child', '@transfer.register(src, copy)'), error='conflicts with the root')
for pair in ('child, dst', 'src, copy'):
    conflict = 'using "std:exceptions" AssertionFailedError\n' + session.replace(
        'copy <- child', '@transfer.register(' + pair + ')').replace(
        'catch (err:const NullPointerException)', 'catch (err:const AssertionFailedError)', 1).replace(
        'const ref copy = make Link in D { key <- 19:UInt64; next = dst }',
        'const ref copy = dst.next').replace(
        'x = make Link in d', 'x = make Link in d; y = make Link in d').replace(
        'x.next = x', 'x.next = y; y.key <- 0:UInt64; y.next = x').replace('ref x:Link,', 'ref x:Link, y:Link,')
    check(conflict, '88 13 41')

written = (here / 'Written.cod').read_text()
check(written, '41 42 ' * 2)
# The published destination keeps its old edge on failure. The written
# procedure's earlier key write remains visible.
check(bounded.replace('transfer Link { next }', written[written.index('using "cod/lang"'):written.index('region Pool')]),
      '73 41 41')
check(written.replace('root <- a', 'root <- b'), '42 41 ' * 2)
check(written.replace('a.next = b', 'a.next = a').replace('a.next is b', 'a.next is a').replace(
    'root.next is not root', 'root.next is root'), '41 41 ' * 2)
check(written.replace('dst', 'result').replace('child', 'other').replace('fresh', 'found'), '41 42 ' * 2)
for old, new in (
        ('dst.next = peer', 'dst.key <- peer.key'),
        ('@transfer.register(child, fresh)', ''),
        ('fresh <- child', '@transfer.register(child, fresh)'),
        ('fresh <- child', 'fresh <- child; fresh <- child'),
        ('dst.next = fresh', 'dst.next = child'),
        ('dst.next = fresh', 'dst.next = fresh; behave @print(fresh.key)')):
    check(written.replace(old, new), error='joint initialization')
check(written.replace('dst.key <- src.key', ''), error='uninitialized field')
check(written.split('region Pool')[0].replace('dst.next = peer', 'dst.key <- peer.key'), error='joint initialization')
check(written.replace('fresh = make Link in D', 'fresh = make Link in S'), error=': error:')
check(written.replace('init dst', 'dst'), error='joint initialization')
print('Written cycle, self-loop, renamed bindings and joint duties checked')

managers = (here / 'Managers.cod').read_text()
check(managers, '73 91 17 2 52')
normal = managers.replace('    assert pool.total != 52:UInt64\n', '')
check(normal, '17 43 17 2 52')
check(normal.replace('    const ref dst =', '''    const ref b = make Item in s { bytes <- 43:UInt64 }
    const ref dst =''').replace('last = a', 'last = b'), '17 43 17 3 53')
fresh = normal.replace('by second', 'by noreuse')
check(fresh, '17 43 17 2 50')
check(fresh.replace('behave @print(warm.bytes)', 'assert warm.bytes == 71:UInt64'), '73 43 17 2 50')
other = normal.replace('    const ref dst = make Pair in s', '''    own region other:Store <- make region g:Store {
        manager = make Pool in g { total <- 10:UInt64; next = null }
        second = make Pool in g { total <- 20:UInt64; next = null }
    }
    const ref dst = make Pair in other''').replace(
    'scoped(dst, src, s.second)', 'copy(dst, src)').replace(
    'behave @print(item.bytes)', 'behave @print(other.manager.total)\n    behave @print(item.bytes)')
check(other, '10 17 1 50')
print('Fixed manager on mapped misses, nested selection, independent owner, failure and noreuse restoration checked')

# The allocator sits on the actual destination, even through a procedure
# with a different formal name. The enclosing construction and the fresh
# child each enter the manager once. The back edge is a hit.
def managed_ring(client):
    return 'using "cod/lang" Reuse\n' + client.replace('region Pool {}', '''data Manager <: Reuse { calls:UInt64, ptr next:Manager }
region Pool { ref manager:Manager }
proc claim_fixed(manager:Manager in D) -> raw ptr Link in D ∀[owner D] {
    manager.calls <- manager.calls + 1
    return null in D
}
proc copy(out:Link in D, src:const Link in S) -> UInt64 ∀[owner D, const owner S] {
    out <- src
    return out.key
}''').replace('        root <- a', '''        const ref warm = make Link in d by d.manager { key <- copy(root, a); next = root }
        behave @print(warm.key)
        behave @print(d.manager.calls)''').replace('width -> ptr_bits) {}', '''width -> ptr_bits) d:Pool {
        manager = make Manager in d { calls <- 0:UInt64; next = null }
    }''').replace('width) -> ptr_bits) {}', '''width) -> ptr_bits) s:Pool {
            manager = make Manager in s { calls <- 0:UInt64; next = null }
        }''')


for client in (rings, written):
    check(managed_ring(client), '41 2 41 42 ' * 2)
check(managed_ring(written).replace('out <- src', '(<-)(out, src)'), '41 2 41 42 ' * 2)

borrow = (here / 'Borrow.cod').read_text()
check(borrow, '41')
check(borrow.replace('find(dst, src)', 'find(dst, src); behave @print(dst.key)'), '41 41')
check(borrow.replace('x <- a', 'find(x, a)'), error='cod/lang::@transfer')
check(borrow.replace('find(dst, src)', 'effect return find(dst, src)'), error='cod/lang::@transfer')
check(borrow.replace('find(dst, src)', '''const ref other = make Link in D { key <- 0:UInt64; next = null }
    find(other, src)'''), error='cod/lang::@transfer')
check(borrow.replace('proc find', 'export proc find'), error='supported compiler profile')
print('Direct helper shares the root under the original roles and cannot transfer or supply the session')
