"""Run from the primary checkout with the private build directory as argument."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import os
import resource
import sys

import cases
import model

resource.setrlimit(resource.RLIMIT_STACK,(64 << 20,resource.getrlimit(resource.RLIMIT_STACK)[1]))
work = Path(sys.argv[1]).resolve()
base, trial = [work / stage / 'build/bin/cod-booter' for stage in ('base','trial')]
root = cases.here.parents[2]
tail = root / 'workloads/level-2/tail-transfer'
clang = root / '.deps/llvm/bin/clang'
runtime = root / 'build/lib/libcod-runtime.a'
observer = cases.here.parent / 'fixity-expressions/observe_move.c'
transfer_error = 'cannot prove this call can enter after cleanup'
view_limit = 'lexical record is outside the supported compiler profile'
allocation = 'const owner cannot supply allocation'
stops = dict(miniBind=':15:20: error: generic call instantiation',concrete=':50:12: error: operand checking failed (code 10)',
             mini=view_limit,full=view_limit,alone=view_limit,fields='generic call instantiation is outside',
             operator='this infix spelling requires',again=transfer_error,expired=transfer_error,
             borrow=transfer_error,slot='(code 5)',mutableRoot='(code 7)',write='(code 7)',slotWrite='(code 7)',strengthen='(code 7)',
             allocate=allocation,sharedAllocate=allocation)
recover = set(stops) - {'miniBind','concrete','mini','full','alone','fields','operator'}
plain = dict(miniOrdinary='2',miniScalarBind='20',ordinaryMini='2', scalarMini='2', view='12',parts='12',transfer='13',loan='3 4',anchor='13',relay='13',different='18',
             both='12 13',sequence='1 7 3 13',reverse='13',coincident='13')
costs = {'view','parts','transfer','loan','anchor','relay','both','Receiver','Scalar'}


def expect(form, move=True, prepared=False, spare=False):
    output = []
    for failure in range(5):
        row = model.trace(form,failure,move)
        if prepared:
            output.append(9)
        if spare and failure == 0:
            row[-1] = 18
        output.extend(row)
    return ' '.join(map(str,output))


def suite():
    inputs = dict(cases.sources())
    for label in ('view','parts','transfer','borrow','anchor','relay','loan','Receiver','Scalar','full'):
        answer = plain.get(label, expect('view',prepared=True))
        error = stops.get(label)
        if label in ('transfer','anchor'):
            error = transfer_error
        yield base,label,inputs[label],answer,error,None
    for label,src in inputs.items():
        answer = plain.get(label,expect('view',prepared=True,spare=label == 'ReceiverOther'))
        yield trial,label,src,answer,stops.get(label),None
        if label in recover:
            yield trial,label+'Later',src+cases.later,'',stops[label],None
    for form in model.forms:
        for width,move in ((64,False),(32,True),(64,True)):
            src = cases.schedule(cases.variant(cases.instrumented,form),width,move)
            tag = str(width) if move else 'Stable'
            yield trial,'Trace'+form.title()+tag,src,expect(form,move),None,3 if move else 0
    for label in ('Receiver','Scalar'):
        yield trial,label+'32',cases.schedule(inputs[label],32,True),expect('view',prepared=True),None,3
    loans = (tail/'Loans.cod').read_text().replace('where [','∀[')
    yield trial,'Loans',loans,'17 17 41 17 17 41',None,6


def invoke(cmd):
    return run(cmd,text=True,capture_output=True)


def link(d, obj, expected, moves):
    run([clang,'-O1','-DTRACE_MOVES','-Wl,--wrap=mremap',observer,obj,runtime,'-o',d/'go'],check=True)
    result = invoke([d/'go'])
    assert result.returncode == 0 and result.stdout.split() == expected.split(), (obj,result)
    log = result.stderr.splitlines()
    assert set(log) <= {'move','large move'} and log.count('large move') == moves, (obj,log)


def exercise(args):
    tool,label,src,answer,error,moves = args
    name = ('base-' if tool == base else '') + label
    with TemporaryDirectory(prefix=name+'-',dir=work) as tmp:
        d = Path(tmp)
        path = d/'Client.cod'
        path.write_text(src)
        output = d/'provider'
        output.mkdir()
        for mode in ('--check-declarations','--emit-c-provider','--run'):
            args = [tool,mode,path]
            if mode == '--emit-c-provider':
                args.append(output)
            p = invoke(args)
            reason = name,mode,p.returncode,p.stderr,p.stdout
            if error:
                assert p.returncode in (1,8) and error in p.stderr, reason
                assert not p.stdout and not list(output.iterdir()), reason
                if tool == trial and label.startswith('borrow'):
                    assert ':51:25: error:' in p.stderr, reason
                if label.endswith('Later') and mode != '--run':
                    assert p.returncode == 8 and 'diagnostic coverage incomplete' in p.stderr, reason
                    later = f':{len(src.splitlines())}:33: error:'
                    assert p.stderr.find(later) > p.stderr.index(error) and 'return expects UInt64, got Int64' in p.stderr, reason
            else:
                assert p.returncode == 0 and not p.stderr,reason
                if mode == '--emit-c-provider':
                    assert (output/'cod_providers.c').is_file(),reason
                if mode == '--run':
                    assert p.stdout.split() == answer.split(), (reason,answer)
        measure = tool == trial and (label in costs or label in ('TraceView64','TraceTransfer64'))
        symbols = {}
        if not error and (measure or moves is not None):
            obj = d/'use.o'
            run([tool,path,obj],check=True)
            if measure:
                size = run(['size',obj],check=True,capture_output=True,text=True).stdout.splitlines()[1].split()[0]
                print(name,'lines',len(src.splitlines()),'text',size,flush=True)
                if label in ('parts','transfer'):
                    for row in run(['nm','-S','--defined-only',obj],check=True,capture_output=True,text=True).stdout.splitlines():
                        fields = row.split()
                        if len(fields)==4 and fields[-1].startswith('cod.proc.'):
                            symbols[fields[-1]] = int(fields[1],16)
            if moves is not None:
                link(d,obj,answer,moves)
        return name, symbols, moves, (tool == base, bool(error))


def depth():
    with TemporaryDirectory(dir=work) as tmp:
        d = Path(tmp)
        path = d/'Depth.cod'
        path.write_text((tail/'Depth.cod').read_text())
        run([trial,'--check-declarations',path],check=True)
        run([trial,path,d/'depth.o'],check=True)
        run([clang,'-O1','-Wl,--wrap=printf',tail/'observe.c',d/'depth.o',runtime,'-o',d/'go'],check=True)
        result = run(['bash','-c','ulimit -s 512 && exec "$1"','depth',d/'go'],check=True,text=True,capture_output=True)
        lines = [s.split() for s in result.stdout.splitlines()]
        assert [s[0] for s in lines] == ['210','21000000','41','41'], lines
        assert [s[1] for s in lines] == ['samples=22','samples=2000002']*2, lines
        assert lines[0][2]==lines[1][2] and lines[2][2]==lines[3][2],lines
        print(result.stdout.strip())


if __name__ == '__main__':
    assert __debug__
    model.check()
    tasks = list(suite())
    jobs = int(os.environ.get('JOBS', '4'))
    counts = Counter()
    entries = {}
    with ThreadPoolExecutor(jobs) as pool:
        # Each small client has its own working directory. Bootstrap builds run serially.
        for name,syms,moves,category in pool.map(exercise,tasks):
            counts[category] += 1
            if syms:
                entries[name] = syms
            if moves is not None:
                print(name,moves,'large moves',flush=True)
    private = entries['transfer'].keys() - entries['parts'].keys()
    assert len(private) == 1 and entries['parts'].keys() <= entries['transfer'].keys()
    print('extra entry text',entries['transfer'][private.pop()])
    for (original,stop),count in sorted(counts.items()):
        print('base' if original else 'trial','stop' if stop else 'pass',count,'per mode')
    depth()
