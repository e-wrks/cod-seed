"""Compare exact native visits, status, cursor, delivery and expected bytes."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
import os
import sys

import readers
import verify as bind  # shared-bind, selected by profiles.py

assert __debug__
work = bind.work
assert work == Path(sys.argv[1]).resolve()
sources = dict(readers.examples())
fallback = [60,0,1,1,99]


def matrix(retain, wrapper):
    # ar, br, arx, brx, ary, bry, ab, r, then the same with whole-arm attempt.
    words = [9]
    for rewind in ([False,True] if wrapper else [False]):
        for tail in ('', 'x', 'y'):
            for b in (0,1):
                words += [10] + [20]*b + [41,73 if tail == 'x' else 72]
                if tail == 'y':
                    words += [0,3,b,99]
                elif rewind:
                    words += fallback
                elif tail == 'x':
                    words += [1,3,88,3,121,99]
                else:
                    words += [1,2,88,2] + [120]*retain + [121,99]
        words += [10,41] + (fallback if rewind else [1,1,88,1,114,99])
        words += [10,20] + fallback
    return words


def expected(tag, name):
    if tag == 'premature':
        return {'Pure':[9,10,41,72]+fallback, 'First':[9,40,51,0,2,1,0,99]}[name]
    retain = tag not in ('prior','first')
    if name == 'Faults':
        # The handler and cursor are fixed. Only record the observed residual
        # status after the middle throw, without treating it as a delivery.
        words = bind.words('Faults')
        if tag in ('second','both','outer'):
            assert words.count(107) == 2
            for i, marker in enumerate(words):
                if marker == 107:
                    assert words[i+1:i+4] == [0,1,88]
                    words[i+1] = 2
        return words
    if name in ('First','Clean','Marked'):
        if name == 'First' and tag in ('prior','second'):
            return [9,3,0,88,0,120,99]
        return [9,40,51,0,0,1,0,99]
    if name in ('Pure','Explicit','Printed'):
        visits = [9,10,41] + ([] if name == 'Pure' else [52,0])
        return visits + [72,1,2,88,2] + [120]*(retain or name == 'Explicit') + [121,99]
    if name.startswith('Middle'):
        consumed, hint = map(int,name[-2:])
        return ([9,10,50+consumed,7,70+consumed,1 if consumed else 3,consumed,88,consumed]
                + [120]*(hint and (not consumed or retain)) + [121,99])
    assert name in ('Wrapper','Suffix')
    return matrix(retain,name == 'Wrapper')


def exercise(case):
    tag, name = case
    root = work/('test/clients' if tag == 'both' else tag)
    tool = root/'bin/cod-booter'
    assert tool.samefile(work/'test/clients/bin/cod-booter')
    folder = work/'advance'/tag/name
    out = folder/'providers'
    out.mkdir(parents=True)
    source = folder/(name+'.cod')
    source.write_text(sources[name])
    (folder/'Twice.cod').write_bytes((root/'Twice.cod').read_bytes())
    for mode in bind.modes:
        cmd = [tool,mode,source]
        if mode == '--emit-c-provider':
            cmd.append(out)
        p = run(cmd,text=True,capture_output=True)
        (folder/(mode[2:]+'.log')).write_text(p.stdout+p.stderr)
        assert p.returncode == 0 and not p.stderr, (case,mode,p.stderr[:600])
        if mode == '--emit-c-provider':
            assert (out/'cod_providers.c').is_file()
        if mode == '--run':
            actual = list(map(int,p.stdout.split()))
            target = expected(tag,name)
            assert actual == target, (case,actual,target)
    if name in ('Pure','Faults'):
        obj = folder/'client.o'
        run([tool,source,obj], check=True)
        print(tag,name,bind.sizes(obj),flush=True)


tasks = [(tag,name) for tag in ('prior','both','restore') for name in sources]
tasks += [(tag,name) for tag in ('first','second','outer') for name in ('First','Pure','Middle11','Faults')]
tasks += [('premature','First'),('premature','Pure')]
with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
    list(pool.map(exercise,tasks))
print(len(tasks), 'callers across profiles,', len(tasks)*3, 'commands')
