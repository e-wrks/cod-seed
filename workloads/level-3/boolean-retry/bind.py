"""Run only the previous trial-side expectations, in separate client library trees."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
from subprocess import run
import sys

assert __debug__
prior = Path(__file__).resolve().parent.parent/'shared-bind'
sys.path.insert(0, str(prior))
import verify as previous

work = previous.work
for stage in ('base','test'):
    run(['bash',prior/'clients.sh',work/stage],check=True)
previous.model.check()
tasks = [task for task in previous.suite() if task[0].relative_to(work).parts[0] not in ('base','baseRaw')]
with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
    counts = Counter(pool.map(previous.exercise,tasks))
print(counts,len(tasks)*3,'shared-bind commands')
