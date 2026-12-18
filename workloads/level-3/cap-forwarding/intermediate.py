"""Keep d234833's literal cap plus nominal parent as a negative."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'action-intermediate'))
import verify as prior

# The earlier parser now reaches module selection too. Use the reference
# in the harness slot that stages Ordinary and Pricing for both compilers.
prior.before=prior.profile(prior.work/"reference/build/bin/cod-booter","reference")


def jobs():
    for tool,label,text,want in prior.suite():
        if tool not in (prior.trial,prior.private):
            continue
        if label=='NoHead':
            yield prior.before,'EarlierNoHead',text,('7:15','name binding failed (code 3)')
            # The cap now parses. It cannot serve as Scale's abstract parent.
            want=('7:15','name binding failed (code 3)')
        yield tool,label,text,want


tasks=list(jobs())
with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
    print(Counter(pool.map(prior.check,tasks)),len(tasks)*3,'commands')
