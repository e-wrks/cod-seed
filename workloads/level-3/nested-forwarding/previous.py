"""Replay d234833 action clients against the patched inferred compiler."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import mkdtemp
import os
import sys

assert __debug__
work = Path(sys.argv[1]).resolve()
stage = Path(mkdtemp(prefix='prior-',dir=work))
for target,source in [('base','base'),('trial','fixed')]:
    (stage/target).symlink_to(work/source,target_is_directory=True)
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'action-intermediate'))
sys.argv[1]=str(stage)
import verify

calls=[job for job in verify.suite() if job[0] in (verify.trial,verify.private)]
with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
    print(Counter(pool.map(verify.check,calls)),len(calls)*3,'commands')
