"""Nonblank lines, with all imports and comments. Count complete edited files."""
from difflib import SequenceMatcher
from pathlib import Path
import sys

stage = Path(sys.argv[1])
app = stage / "workloads/level-3/manifest"
here = Path(__file__).parent


def lines(path):
    return [line for line in path.read_text().splitlines() if line.strip()]


def change(left, right):
    add = remove = 0
    for tag, a, b, c, d in SequenceMatcher(None, left, right, autojunk=False).get_opcodes():
        if tag != 'equal':
            add += d - c
            remove += b - a
    return f'{len(right)} (+{add}/-{remove})'


for root, suffix in [(app, 'cod'), (stage / 'hs', 'hs')]:
    print(suffix)
    for variant, parent in [('base', 'base'), ('limits', 'base'), ('copy', 'limits'),
                            ('reorder', 'copy'), ('reverse', 'copy'), ('retry', 'reverse'),
                            ('small', 'copy'), ('right', 'copy')]:
        if variant == "retry" and suffix == "cod": continue
        print(variant, change(lines(root / f'{parent}.{suffix}'), lines(root / f'{variant}.{suffix}')))

reader = lines(here / 'Reader.cod')
points = ('using "pcl" { ByteSpan', 'data Note', 'view Destination', 'region Grammar {',
          '# File driver', 'using symbol "pcl/Boundary.cod"', 'proc run(', 'proc check(')
cuts = [next(i for i, line in enumerate(reader) if line.startswith(mark)) for mark in points]
print('Reader imports and naming, leaves, result, assembly, reporting, runner, handoff, input',
      *(b-a for a, b in zip(cuts, cuts[1:] + [len(reader)])))
for path in ('pcl/Boundary.cod', 'pcl/Alternative.cod', 'monad/__modu__.cod', 'monad/Core.cod'):
    print(path, len(lines(stage / 'lib/cod' / path)))
print('Tree', len(lines(here / 'Tree.cod')))
