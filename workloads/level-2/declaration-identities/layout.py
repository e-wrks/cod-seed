#!/usr/bin/env python3
"""v0.7.1 Regions § Layout checksums, at the point of typed access."""
from hashlib import sha256
from pathlib import Path
from uuid import UUID
import subprocess
import sys
import tempfile

fixture = Path(__file__).with_name('ParcelLayout.cod').read_text()
url = 'https://example.org/store'
cod = UUID('2dc9d982-6c87-4666-9b48-170605f0bf3f').bytes


def k(*parts):
    return b''.join(len(p).to_bytes(4, 'big') + p for p in parts)


def d(key, *parts):
    b = bytearray(sha256(key + k(*parts)).digest()[:16])
    b[6] = 128 + b[6] % 16
    b[8] = 128 + b[8] % 64
    return bytes(b)


def fnv(raw):
    value = 14695981039346656037
    for byte in raw:
        value = ((value ^ byte) * 1099511628211) % (1 << 64)
    return value.to_bytes(8, 'little')


def run(*args):
    p = subprocess.run(args, cwd=home, capture_output=True, text=True, timeout=60)
    assert p.returncode == 0 and not p.stderr, p
    return p.stdout


def access(source, write=False, branch='stable', expected=12):
    if not write:
        source = source.replace('true));', 'false));')
    (home / '__main__.cod').write_text(source)
    args = ['--project-git-url', url, '--project-stable-branch', branch]
    if driver.name == 'cod-seed':
        run(driver, *args, '--translate', '__main__.cod', '--emit-llvm', 'reader.ll')
        run(driver.parent / 'clang', 'reader.ll', driver.parents[1] / 'lib/libcod-runtime.a', '-o', 'reader')
        output = run('./reader')
    else:
        output = run(driver, *args, '--run', '__main__.cod')
    assert output == f'{expected}\n', (source, expected, output)


def check_layout(source, width):
    target = home / 'a.dbmr'
    target.unlink(missing_ok=True)
    access(source, write=True)
    raw = target.read_bytes()
    extent = int.from_bytes(raw[-24:-16], 'little')
    assert raw[-32:-24] == b'CoDDBMR\1' and raw[-8:] == fnv(raw[:-8])
    assert len(raw) - 32 - extent == int.from_bytes(raw[-16:-8], 'little')
    desc = raw[extent:-64]
    prefix = k(b'data-layout', b'cod-dbmr-graph-v1')
    assert desc.startswith(prefix) and desc == prefix + k(desc[len(prefix) + 4:])
    assert sha256(desc).digest() == raw[-64:-32]
    package = d(cod, b'package', url.encode(), b'stable')
    module = d(package, b'module', b'__main__.cod')
    parcel = d(module, b'type', b'Parcel')
    assert desc.count(parcel) == desc.count(d(module, b'type', b'Desk')) == 1
    access(source)
    access(source.replace('data Parcel', 'data Other { code:UInt64 }\ndata Parcel'))
    access(source, branch='legacy', expected=92)
    access(source.replace('Parcel', 'Packet'), expected=92)
    swapped = source.replace('mass:UInt64, volume:UInt64', 'volume:UInt64, mass:UInt64')
    access(swapped, expected=92)
    # Preserve the inner layout check in isolation by recomputing the
    # ordinary file checksum after each metadata change.
    missing = raw[:-64] + raw[-32:-16] + len(desc).to_bytes(8, 'little') + raw[-8:]
    unknown = desc.replace(b'graph-v1', b'graph-v2')
    assert unknown != desc
    for name, changed in [
        ('missing', missing),
        ('digest', raw[:-64] + bytes(32) + raw[-32:]),
        ('unknown', raw[:extent] + unknown + sha256(unknown).digest() + raw[-32:]),
        ('different identity', raw.replace(parcel, bytes(16))),
        ('disagreement with matching expected digest', raw.replace(b'mass', b'cost')),
    ]:
        assert changed != raw, name
        target.write_bytes(changed[:-8] + fnv(changed[:-8]))
        access(source, expected=92)
    payload = bytearray(raw)
    payload[extent - 1] ^= 1
    target.write_bytes(payload)
    access(source, expected=92)
    target.unlink()
    access(swapped, write=True)
    other = target.read_bytes()
    assert other[:extent] != raw[:extent] and parcel in other[extent:-64]
    assert len(other) == len(raw) and other[-64:-32] != raw[-64:-32]
    access(source, expected=92)
    target.write_bytes(raw)
    access(source)
    print(width, 'payload', extent, 'descriptor', len(desc), 'digest', raw[-64:-32].hex())
    return raw


for order, vector in [
    ((b'mass', b'volume'), 'cba19cce6344b10310d14b0c99972a1cf0223396ee039b8328da3e018f20d155'),
    ((b'volume', b'mass'), '84f1ad297f060bb2886bc145a7961ea641e2587b425d6073733b2ac6efdf499c'),
]:
    assert sha256(k(b'data-layout', b'example-u64-le-v1', k(order[0], b'0'), k(order[1], b'8'))).hexdigest() == vector

if len(sys.argv) < 2:
    raise SystemExit('supply at least one regular driver')

with tempfile.TemporaryDirectory() as directory:
    home = Path(directory) / 'original'
    (home / '.cod/packages').mkdir(parents=True)
    images = {}
    for cmd in sys.argv[1:]:
        driver = Path(cmd).resolve()
        for width in (32, 64):
            data = check_layout(fixture.replace('64:UInt64, true', f'{width}:UInt64, true'), width)
            assert images.setdefault(width, data) == data
            original = home
            home = Path(directory) / 'relocated'
            (home / '.cod/packages').mkdir(parents=True, exist_ok=True)
            (home / 'a.dbmr').write_bytes(images[width])
            access(fixture.replace('64:UInt64, true', f'{width}:UInt64, true'))
            home = original
