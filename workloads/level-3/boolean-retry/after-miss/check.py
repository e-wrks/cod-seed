"""Expect the old failures and the corrected traces on the identical executables."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import resource
from subprocess import run
import sys

import examples

assert __debug__
resource.setrlimit(resource.RLIMIT_STACK, (64 << 20, resource.getrlimit(resource.RLIMIT_STACK)[1]))
work = Path(sys.argv[1]).resolve()
# Each row holds the complete output. The suffix prints diagnostic offset,
# expected bytes (x=120, z=122), then 99. Outcomes CS, CF, ES, EF are 0..3.
both = {
    'Inline': None,
    'Reject':   [9,20,1,0,40,40,0,3,0,0,120,99],
    'Consumed': [9,20,1,0,50,1,0,1,1,122,99],
    'Original': [9,20,1,0,40,50,1,0,1,1,122,99],
    'Both':     [9,10,41,52,0,0,2,0,99],
    'Commit':   [9,10,41,1,1,88,1,114,99],
    'Real':     [9,10,20,60,0,1,1,99],
}
fallback = [9,10,60,0,1,1,99]
old = dict(both,
    Saved=[9,20,1,0,40,30,1,3,0], Direct=[9,20,1,0,40,0,3,0],
    Left=both['Original'], Right=both['Original'], TrueBit=[9,1,1,40,50,1,0,1,1,122,99],
    Stale=[9,20,1,30,1,3,0,50,1,0,1],
    Independent=[9,20,1,0,40,0,3,1,1,120,99], Sequence=[9,20,1,0,40,0,1,1,1,120,99],
    Read=fallback, Number=fallback, Nested=[9,10,10,60,0,1,1,99], Skip=fallback, Stop=fallback)
empty = [9,20,1,0,40,0,2,0]
read = [9,10,40,51,0,0,1,0,99]
fixed = dict(both,
    Saved=empty, Direct=empty, Left=empty+[0,120,122,99], Right=empty+[0,120,122,99],
    TrueBit=[9,1,1,40,1,2,0,0,120,122,99], Stale=[9,20,1,0,2,0,0,2,0],
    Independent=[9,20,1,0,40,0,2,1,1,120,122,99], Sequence=[9,20,1,0,40,0,0,1,1,120,122,99],
    Read=read, Number=[9,10,40,51,7,0,1,1,99], Nested=read, Skip=[9,10,40,60,0,1,1,99],
    Stop=[9,10,40,45,107,2,0,88,0,97,99])


def exercise(case):
    stage, name, text = case
    guarded = 'using "./Twice.cod"' in text
    root = work/stage/('clients' if guarded else 'build')
    tool = root/'bin/cod-booter'
    folder = work/'after-miss'/stage/name
    out = folder/'providers'
    out.mkdir(parents=True)
    source = folder/(name+'.cod')
    source.write_text(text)
    if guarded:
        (folder/'Twice.cod').write_bytes((root/'Twice.cod').read_bytes())
    for mode in ('--check-declarations', '--emit-c-provider', '--run'):
        cmd = [tool, mode, source]
        if mode == '--emit-c-provider':
            cmd.append(out)
        p = run(cmd, text=True, capture_output=True)
        (folder/(mode[2:]+'.log')).write_text(p.stdout+p.stderr)
        if name == 'Inline':
            assert p.returncode == 1 and ':87:1: error: this scalar symbol supply is unproved' in p.stderr, p.stderr
            assert not p.stdout and not list(out.iterdir())
            continue
        assert p.returncode == 0 and not p.stderr, (stage, name, mode, p.stderr[:500])
        if mode == '--emit-c-provider':
            assert (out/'cod_providers.c').is_file()
        if mode == '--run':
            words = list(map(int,p.stdout.split()))
            target = (fixed if stage == 'test' else old)[name]
            assert words == target, (stage, name, words, target)
    if name in ('Saved','Read'):
        obj = folder/'client.o'
        run([tool,source,obj],check=True)
        table = run(['size','-A',obj],capture_output=True,text=True,check=True).stdout
        print(stage,name,[line.split()[:2] for line in table.splitlines() if line.startswith(('.text ','.rodata '))])
    return guarded


cases = dict(examples.examples())
assert cases.keys() == old.keys() == fixed.keys()
tasks = [(stage,name,code) for stage in ('prev','test') for name,code in cases.items()]
with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
    guards = sum(pool.map(exercise, tasks))
print(len(tasks)*3, 'commands, including', guards*3, 'with guarded choice')
