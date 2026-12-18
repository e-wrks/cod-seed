"""Replay the cc0b756 choice controls on the unchanged private library."""
from pathlib import Path
import os
import sys
from concurrent.futures import ThreadPoolExecutor
from collections import Counter

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / 'choice-exits'))
import verify as prior

if __name__ == '__main__':
    assert __debug__
    prior.model.check()
    tasks = [('test', *case[1:]) for case in prior.suite() if case[0] == 'trial']
    with ThreadPoolExecutor(int(os.getenv('JOBS', '4'))) as pool:
        counts = Counter(pool.map(prior.exercise, tasks))
    print('Original choice profile', counts, len(tasks) * 3, 'commands')
