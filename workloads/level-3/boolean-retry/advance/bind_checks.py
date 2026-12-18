"""Replay the 579ebbd bind controls. check.py compares Faults on all relevant libraries."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import os

from profiles import shared
import verify as bind

assert __debug__ and bind.clients.here == shared
bind.model.check()
tasks = [case for case in bind.suite() if case[0].relative_to(bind.work).parts[0] not in ('base','baseRaw')]
assert sum(case[1] == 'Faults' for case in tasks) == 1
with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
    results = Counter(pool.map(bind.exercise, (case for case in tasks if case[1] != 'Faults')))
print(results, sum(results.values())*3, 'shared-bind commands excluding Faults')
