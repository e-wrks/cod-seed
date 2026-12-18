"""Use the trial-side shared-bind expectations with the two already staged boundaries."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import sys

assert __debug__
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'shared-bind'))
import verify as bind

bind.model.check()
tasks = [case for case in bind.suite() if case[0].relative_to(bind.work).parts[0] not in ('base', 'baseRaw')]
with ThreadPoolExecutor(int(os.getenv('JOBS', '4'))) as pool:
    results = Counter(pool.map(bind.exercise, tasks))
print(results, len(tasks)*3, 'shared-bind commands')
