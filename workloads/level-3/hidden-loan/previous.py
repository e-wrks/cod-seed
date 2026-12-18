"""Previous native controls on the new compiler, excluding pre-view-bind baselines."""
from pathlib import Path
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import sys
import os

sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'view-bind'))
import verify

assert __debug__
jobs = [entry for entry in verify.suite() if entry[0]!=verify.base]
with ThreadPoolExecutor(int(os.environ.get('JOBS','4'))) as pool:
    counts = Counter(pool.map(verify.check,jobs))
print(counts,3*len(jobs),'commands')
