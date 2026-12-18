"""Replay the previous bind profile and keep the installed-context stops explicit."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import sys

shared = Path(__file__).resolve().parent.parent / 'shared-bind'
sys.path.insert(0, str(shared))
import verify as bind

assert __debug__ and bind.clients.here == shared
bind.model.check()
cases = []
changed = {'Spare8','Spare5','full','View'}
for home,name,src,stop in bind.suite():
    if home.relative_to(bind.work).parts[0] in ('base','baseRaw') or name=='Faults':
        continue
    if name in changed:
        line = 51 if name.startswith('Spare') else 50
        assert stop == (f'{line+9}:18',bind.view)
        cases.append((bind.work/'base'/home.name,name,src,stop))
        stop = (f'{line}:12','operand checking failed (code 10)')
        changed.remove(name)
    cases.append((home,name,src,stop))
assert not changed
with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
    counts = Counter(pool.map(bind.exercise,cases))
print(counts,3*len(cases),'shared-bind commands including four baseline controls')
