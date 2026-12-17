"""Inspect the private stage's emitted allocation sizes and the fixture's call graph."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
build = Path(sys.argv[1]).resolve() / 'build'
tool = build / 'bin/cod-booter'


def strides():
    expected = dict(select_projection=[40, 72, 1], explicit_projection=[48],
                    bind_explicit_owners=[48], reserve_inputs=[24], check_named_value_call=[40, 1, 1])
    with (build / 'driver.ll').open() as ir:
        for line in ir:
            if not line.startswith('define '):
                continue
            method = re.search(r'@cod\.method\.\d+\.(\w+)\.native\(', line)
            if not method or method[1] not in expected:
                continue
            units, arrays, sizes = {}, {}, []
            for ins in ir:
                if ins.startswith('}'):
                    break
                stride = re.match(r'  (%\d+) = mul i64 %\d+, (\d+)$', ins)
                header = re.match(r'  (%\d+) = add i64 16, (%\d+)$', ins)
                reserve = re.search(r'@cod_lang_lexical_extent_allocate\(ptr %\d+, i64 (%\d+), i64 8\)', ins)
                if stride:
                    units[stride[1]] = int(stride[2])
                if header and header[2] in units:
                    arrays[header[1]] = units[header[2]]
                if reserve:
                    sizes.append(arrays[reserve[1]])
            assert expected.pop(method[1]) == sizes, (method[1], sizes)
            print(method[1], '16-byte header each, strides', sizes)
    assert not expected, expected


def observe(path, owner, operands):
    out = path / 'call.o'
    subprocess.run([tool, path / 'Run.cod', out], check=True)
    assembly = subprocess.check_output(['objdump', '-d', out], text=True)
    graph = {}
    for line in assembly.splitlines():
        caller = re.match(r'^\w+ <(\w+(?:\.\w+)*)>:', line)
        if caller:
            current = caller[1]
            graph[current] = []
        call = re.search(r'\bcall\s+\w+ <(cod\.proc\.\d+)>', line)
        if call:
            graph[current].append(call[1])
    audit, = graph['main']
    wrapper, amount, unary = graph[audit]
    assert graph[wrapper] == [amount] and len({wrapper, amount, unary, audit}) == 4, graph
    text = path / 'code'
    subprocess.run(['objcopy', '--dump-section', '.text=' + str(text), out], check=True)
    data = text.read_bytes()
    print(owner, operands, 'both callers target', amount, 'unary', unary, '.text bytes', len(data))
    return data


strides()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    # Pin lengths as well as later positions so an omitted clause cannot
    # change unrelated source coordinates in the object comparison.
    for operands in ('identity', 'reversed'):
        samples = []
        for owner in ('written', 'inferred'):
            for name in ('Fees.cod', 'Run.cod'):
                text = (here / name).read_text()
                if operands == 'identity':
                    text = text.replace('z -> b,x -> a,1:UInt64 -> tier', 'x,z,1:UInt64')
                else:
                    text = text.replace('x,z,1:UInt64', 'z -> b,x -> a,1:UInt64 -> tier')
                if owner == 'inferred':
                    for clause in (' where [red -> L,blue -> U]', ' where [blue -> U,red -> L]'):
                        text = text.replace(clause, ' ' * len(clause))
                (root / name).write_text(text)
            samples.append(observe(root, owner, operands))
        assert samples[0] == samples[1], operands
