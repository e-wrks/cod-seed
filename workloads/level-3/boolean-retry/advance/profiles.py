"""Assemble isolated copies of the guarded 579ebbd library for comparison."""
from pathlib import Path
from subprocess import run
import sys

here = Path(__file__).resolve().parent
shared = here.parents[1] / 'shared-bind'
sys.path.insert(0, str(shared))
import clients
from clients import edit

first = '    succeed(@active.run);\n    guard(() => {{ first() }}):void;'
second = 'continue_with(() => {{ succeed(@active.run); guard(() => {{ next() }}):void }}'


def stage(work):
    home = work / 'test/clients'
    pcl = home / 'lib/cod/pcl'
    path = pcl / 'Boundary.cod'
    binding = (pcl / 'Alternative.cod').read_text()
    old = path.read_text()
    both = run(['patch','-s','--batch','--fuzz=0','-o','-',path,here/'advance.patch'],
               text=True, capture_output=True, check=True).stdout
    restored = edit(both, 'export proc advance', (here/'Restore.inc').read_text()+'export proc advance')
    restored = edit(restored, second, 'continue_with(() => {{ guardedStep(() => {{ next() }},@active.run) }}')
    cases = {
        'prior': old,
        'first': edit(both, second, second.replace('succeed(@active.run); ', '')),
        'second': edit(both, first, first.splitlines()[1]),
        'premature': edit(both, second, 'succeed(@active.run);\n    '+second.replace('succeed(@active.run); ', '')),
        'restore': restored,
        'outer': edit(restored, first, '    guardedStep(() => {{ first() }},@active.run);'),
    }
    for tag, text in cases.items():
        clients.alternate_library(work, 'test', tag, binding, text)
    path.write_text(both)
    for tag, text in {**cases,'both':both}.items():
        print(tag, 'boundary bytes', len(text.encode()), 'change', len(text.encode())-len(old.encode()))


if __name__ == '__main__':
    stage(Path(sys.argv[1]).resolve())
