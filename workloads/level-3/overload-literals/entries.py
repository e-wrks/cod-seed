"""Check the emitted targets against typed controls on the Linux x86-64 trial."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
tool = Path(sys.argv[1]).resolve()
caller = (here / 'Call.cod').read_text() + (here / 'second.inc').read_text()


def calls(root, source):
    path = root / 'Call.cod'
    out = root / 'call.o'
    path.write_text(source)
    subprocess.run([tool, path, out], check=True)
    graph = {}
    for line in subprocess.check_output(['objdump', '-d', out], text=True).splitlines():
        heading = re.match(r'^\w+ <([\w.]+)>:', line)
        if heading:
            function = heading[1]
            graph[function] = []
        target = re.search(r'\bcall\s+\w+ <(cod\.proc\.\d+)>', line)
        if target:
            graph[function].append(target[1])
    wrapper, first, second = graph['main']
    original, = graph[wrapper]
    return original, first, second


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    (root / 'Base.cod').write_text((here / 'Base.cod').read_text())
    typed = caller.replace('original(1)', 'original(1:UInt64)', 1).replace('original(1)', 'original(1:UInt8)')
    pair = calls(root, typed)
    wide, first, narrow = pair
    assert wide == first and wide != narrow, pair
    print('typed', *pair)
    for operand in ('256', '((256)) -> n'):
        selected = calls(root, caller.replace('original(1)', f'original({operand})'))
        assert selected == (wide, wide, wide), selected
        print(operand, *selected)
    local = caller
    for name in ('low', 'high'):
        local = local.replace('behave @print(original(1));', f'val {name} <- 1;\nbehave @print(original({name}));', 1)
    selected = calls(root, local)
    assert selected == (wide, narrow, wide), selected
    print('bindings', *selected)
