"""Verify complete native clients, including failing forms. Use a fresh private prefix."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
from tempfile import mkdtemp
import os
import resource
import sys

import clients
import model

resource.setrlimit(resource.RLIMIT_STACK,(64 << 20,resource.getrlimit(resource.RLIMIT_STACK)[1]))
work = Path(sys.argv[1]).resolve()
ordinary = [99,10,20,30,41]
legacy = [9,10,20,40,51,0,2,1,0,99,10,30,40,51,0,2,1,0,99,10,41,52,0,2,2,0,99,
          10,20,41,52,7,2,2,1,99,10,41,51,0,2,1,0,99]
small = [('r',False),('r',True),('ar',False),('br',False),('ab',False)]
wrong = 'operand checking failed (code 2)'
missing = 'no selected knowhow implementation'
checked = 'this checked exception must be caught or declared'
generic = 'generic call instantiation is outside'
interface = 'generic interface recipe is outside'
view = 'lexical record is outside'
modes = ('--check-declarations','--emit-c-provider','--run')


def small_rows(trace=False):
    out = [9]
    for text, empty in small:
        if trace:
            out.extend([77,77])
        out.extend(model.recognize(text,empty,False,False) + [99])
    return out


def matrix(name):
    out = [9]
    for case in model.schedules():
        if name in ('Ready','Suffix','Try','TrySuffix') and (
                case[2] != name.endswith('Suffix') or case[3] != name.startswith('Try')):
            continue
        if name == 'Placeholder':
            row = model.sequence(*case, scalar=True)
            if row[-1] == 88:
                row += [row[-2], ord('y')]
        else:
            row = model.recognize(*case)
        out.extend(row + [99])
    return out


def words(name):
    if name in ('Ready','Suffix','Try','TrySuffix','Wrapped','AdaptedMatrix','Placeholder'):
        return matrix(name)
    if name.startswith('Plain'):
        return [10 + int(name[-1])]
    if name.startswith(('Scalar','Receiver')):
        value = 12 if name.startswith('Scalar') else 10 + int(name[-1])
        return [9,10,11,20,30,31,21,value,9,10,11,90,41,9,10,11,91,41,
                9,10,11,20,30,31,21,91,41,9,10,11,20,30,31,21,90,41]
    return dict(
        Reader=small_rows(), Direct=small_rows(), Adapted=small_rows(), Cold=[9],
        Legacy=legacy, TraceUse=ordinary, Checked=[99,10,20,41],
        Packets=[10,20,1011,1012,1111,103,10,20,1031,1032],
        Both=small_rows()+ordinary, Alias=small_rows()+ordinary,
        Marked=small_rows(True)+ordinary,
        Focus=[9,10,30,40,3,0,88,0,97,114,99,10,20,3,0,88,0,97,98,99,10,41,1,1,88,1,114,99],
        Hints=[9,10,30,40,50,0,2,0,0,0,97,121,99,10,20,3,0,88,0,97,98,99,10,41,1,1,88,1,114,99],
        Faults=[9,10,20,60,0,1,1,99,10,30,40,45,51,0,0,1,0,99,10,41,45,107,0,1,88,0,99,
                10,203,2,0,88,0,99,10,41,45,107,0,1,88,0,99],
        Admitted=[9,10,20,10,60,0,1,1,99,10,30,2,0,0,99,10,0,1,0,99,10,20,0,1,1,99,10,0,1,0,99],
        Unguarded=[9,10,20,60,0,1,1,99,10,30,40,51,0,2,1,0,99,10,41,52,0,2,2,0,99,
                   10,20,41,52,7,2,2,1,99,10,41,60,0,1,1,99],
        miniOrdinary=[2],miniScalarBind=[20]
    )[name]


def suite():
    roots = clients.profiles(work)
    inputs = dict(clients.clients(roots['test']))
    stops = {
        'Wrong': ('101:22',wrong), 'Second': ('101:22',wrong),
        'Missing': ('101:22',missing), 'NoOrdinary': ('131:21',missing),
        'NoChoice': ('101:22',missing), 'DropFault': ('83:13',checked), 'DropIntro': ('83:13',checked),
        'Unsupplied': ('110:1','no installed here symbol'),
    }
    for stage in ('base','test'):
        host = roots[stage]
        for name in ('TraceUse','Checked','Packets'):
            yield host,name,None,None
        yield roots[stage+'Raw'],'Legacy',clients.legacy(),None
    yield roots['base'],'Reader',clients.reader,('32:1',interface)
    for name, src in inputs.items():
        yield roots['test'],name,src,stops.get(name)
    yield roots['scope'],'Try',clients.rewound(require_y=False),None
    yield roots['scope'],'TrySuffix',clients.rewound(),None
    yield roots['free'],'Free',clients.rewound(free=True),('110:21',generic)
    yield roots['trace'],'Marked',inputs['Both'],None
    yield roots['unconditional'],'Unguarded',inputs['Reader'],None
    yield roots['scalar'],'Placeholder',inputs['AdaptedMatrix'],None
    for tag in ('early','late'):
        yield roots[tag],tag,clients.reader,None
    for tag in ('type','field','cross','read'):
        stop = ('32:1',interface) if tag in ('cross','read') else ('101:22',generic)
        yield roots[tag],tag,clients.reader,stop
    # Replay the private stored-view and bundled operator clients without
    # replacing the bundled vocabulary, then select the experimental one.
    inputs = dict(clients.borrowed())
    stops = dict(miniBind=('15:20',generic), mini=('10:18',view), full=('59:18',view),
                 concrete=('50:12','operand checking failed (code 10)'))
    for name, src in inputs.items():
        if name.startswith('Spare'):
            yield roots['test'],name,src,('60:18',view)
        else:
            yield work/'test'/'build',name,src,stops.get(name)
    yield roots['test'],'Small',inputs['miniBind'].replace('type Parsing;',
        'using "pcl/Alternative.cod" { Parsing, Monad };'),('15:20','selected callable has no supported native import signature')
    yield roots['test'],'View',inputs['full'].replace('Alternative.cod" Parsing;',
        'Alternative.cod" { Parsing, Monad };'),('59:18',view)


def sizes(path):
    rows = run(['size','-A',path],check=True,text=True,capture_output=True).stdout.splitlines()
    fields = [r.split() for r in rows if r.split()]
    return {r[0]:int(r[1]) for r in fields if r[0] in ('.text','.rodata')}


def exercise(args):
    home, name, src, stop = args
    path = home / (name+'.cod')
    if src is not None:
        path.write_text(src)
    log = Path(mkdtemp(dir=home, prefix='logs-'+name+'-'))
    out = log/'out'
    out.mkdir()
    tool = home/'bin/cod-booter'
    label = home.relative_to(work),name
    for mode in modes:
        cmd = [tool,mode,path]
        if mode == '--emit-c-provider':
            cmd.append(out)
        p = run(cmd,text=True,capture_output=True)
        (log/(mode[2:]+'.log')).write_text(p.stdout+p.stderr)
        why = label, mode, p.returncode, p.stderr[:500]
        if stop:
            loc, message = stop
            assert p.returncode in (1,2,8) and f':{loc}: error: {message}' in p.stderr, why
            assert not p.stdout and not list(out.iterdir()), why
            if name in ('NoChoice','NoOrdinary','Wrong','Second','Missing','DropFault','DropIntro') and mode != '--run':
                tail = f':{len(src.splitlines())}:' + ('26: error: '+checked if message == checked else '33: error: operand checking failed (code 10)')
                assert p.returncode == 8 and p.stderr.find(tail) > p.stderr.index(message), why
                assert 'diagnostic coverage incomplete' in p.stderr and p.stderr.count('error:') == 2, why
        elif mode == '--run' and name in ('early','late'):
            assert p.returncode == 70 and 'unhandled CoD exception 9' in p.stderr, why
            provider = (home/'lib/cod/pcl/Alternative.cod').read_bytes()
            pos = provider.index(b'_ -> throw',provider.index(b'data Bound')) if name == 'early' else provider.rindex(b'_ -> throw')
            assert f'byte {pos+5}:' in p.stderr, (why,pos)
            assert list(map(int,p.stdout.split())) == ([9] if name == 'early' else [9,10,20,60,0,1,1,99,10,30]), why
        else:
            assert p.returncode == 0 and not p.stderr, why
            if mode == '--emit-c-provider':
                assert (out/'cod_providers.c').is_file(), why
            if mode == '--run':
                seen = list(map(int,p.stdout.split()))
                assert seen == words(name), (why,seen[:60],words(name)[:60])
    if not stop and name in ('Both','Reader','TraceUse','Legacy','Direct','Receiver8','Scalar8','Wrapped','Ready','Suffix','Try','TrySuffix'):
        obj = log/'client.o'
        run([tool,path,obj],check=True)
        print(home.relative_to(work),name,len(path.read_text().splitlines()),sizes(obj),flush=True)
    return 'negative' if stop else 'presence trap' if name in ('early','late') else 'positive'


if __name__ == '__main__':
    assert __debug__
    model.check()
    tasks = list(suite())
    for stage in ('base','test'):
        print(stage,sizes(work/stage/'build/bin/cod-booter'))
    with ThreadPoolExecutor(int(os.getenv('JOBS','4'))) as pool:
        counts = Counter(pool.map(exercise,tasks))
    print(counts,len(tasks)*3,'commands')
