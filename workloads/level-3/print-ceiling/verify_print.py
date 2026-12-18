"""Require the admission location and the cap declaration in all applicable modes."""
from examples import (verify, modes, bp, one, later, base, final, installed, sample, silent, idle,
                      renamed, wider, members, ceiling, historical, reduced, notify,
                      helper)

outside = 'the receiver requires a symbol outside the declared cap'
parser = 'source read failed (code 25)'
old = 'operand checking failed (code 186)'


def earlier():
    for tool in installed:
        for name,src in reduced().items():
            if name not in ('First','Last','Unrelated'):
                yield tool,name,historical(src),'19'
        yield tool,'Idle',historical(idle(sample)),''
        yield tool,'Lists',historical(sample,True,True),'19'
        yield tool,'Method',historical(sample,True),('11:5',old)
        yield tool,'Action',historical(sample,False,True),('11:5',old)
        yield tool,'NoName',historical(sample).split('\n',1)[1],('4:12','name binding failed (code 1)')
        for name,src in [('Original',sample),('Members',ceiling(sample,members)),('Output',ceiling(sample))]:
            yield tool,name,src,('2:1',parser)


def stop(src):
    line = next(i for i,row in enumerate(src.splitlines(),1) if row.startswith(('    action read:', '    action score:')) and ' = ' in row)
    return f'{line}:5',outside


def recovery(tool,name,src):
    yield tool,name,src,stop(src)
    more = src+later
    results = {mode: stop(src) for mode in modes[:2]}
    results[modes[2]] = (f'{len(more.splitlines())}:33','operand checking failed (code 10)')
    yield tool,name+'Recovery',more,results


def checks(tool):
    before = tool==base
    rows = reduced()
    rows['FromAlias'] = one(renamed,'using symbol "std:io"','symbol from "std:io"')
    rows['Import'] = notify('using "./Helper.cod" notify\n').replace('notify();','notify(19:UInt64);')
    rows['Deep'] = notify(helper+'proc relay() -> void { notify() }\n').replace('    notify();','    relay();')
    rows['Late'] = one(notify(helper),helper,'')+helper
    rows['DeferredCall'] = one(notify(helper),'    notify();','    defer { notify() };')
    rows['FalseBranch'] = one(sample,'behave @print(19:UInt64);','if (false) { behave @print(19:UInt64) };')
    rows['Uncalled'] = one(silent,'region Arena',helper+'region Arena')
    for name,src in rows.items():
        value = '' if name in ('First','Last','Unrelated','Uncalled','FalseBranch') else '19'
        for key,text,want in [(name,src,value),(name+'Idle',idle(silent if name=='Caller' else src),'')]:
            if before or name in ('Caller','Unrelated','Uncalled'):
                yield tool,key,text,want
            else:
                yield from recovery(tool,key,text)
            decl = wider.replace('@print','@show') if name in ('Alias','FromAlias') else wider
            yield tool,key+'Output',ceiling(text,decl),want
    yield tool,'Public',ceiling(sample,members),('2:12',parser)
    yield tool,'PublicIdle',idle(ceiling(sample,members)),('2:12',parser)
    yield tool,'Silent',silent,''
    other = 'val symbol @print:UInt64;\n'
    different = one(renamed,'cap Ordinary;',other+'cap Ordinary with (@print);')
    same = 'using symbol "std:io" @print as @show\n'+ceiling(sample,wider.replace('@print','@show'))
    yield tool,'TwoNames',same,'19'
    yield tool,'OtherSymbol',idle(different),'' if before else stop(different)
    yield tool,'Both',idle(one(different,'(@print)','(@print,@show)')),''
    # Niladic void helpers in a separate module meet a different interface gate.
    noargs = notify('using "./Helper.cod" notify;\n')
    standalone = {mode: ('7:5','selected callable has no supported native import signature')
                  for mode in modes[:2]}
    yield tool,'Niladic',noargs,{**standalone,modes[2]:'19' if before else stop(noargs)}
    yield tool,'NiladicOutput',ceiling(noargs),{**standalone,modes[2]:'19'}
    # Adding a second call operator to the receiver stops before family admission.
    extra = 'const proc Check.(())(n:UInt64) -> UInt64 { behave @print(n); return n }\n'
    for key,anchor in [('MethodFirst','const proc Check'),('MethodLast','proc demo')]:
        yield tool,key,one(silent,anchor,extra+anchor),('12:5',old)
    yield tool,'NoSelection',sample.split('\n',1)[1],('5:12','name binding failed (code 1)')


def run(name,jobs):
    jobs = list(jobs)
    verify.verify(name,jobs)
    for tool,label,src,want in jobs:
        for mode in modes:
            outcome = want.get(mode) if isinstance(want,dict) else want
            if isinstance(outcome,tuple) and outcome[1] == outside:
                origin = next(n for n,line in enumerate(src.splitlines(),1) if line.startswith('cap Ordinary'))
                log = (bp.out/tool.parents[2].name/label/mode).read_text()
                note = f':{origin}:1: related location'
                assert log.index(note)>log.index(outside),log
                if src.endswith(later):
                    end = f':{len(src.splitlines())}:33: error: operand checking failed (code 10)'
                    assert log.index(end)>log.index(note),log


if __name__=='__main__':
    verify.verify('installed',earlier())
    for compiler in (base,final):
        run(compiler.parents[2].name,checks(compiler))
