"""Replay #31, the exchange discriminator and the two private native builds."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
from tempfile import mkdtemp
import os
import resource
import sys

import cases as c
from cases import one, through, market, end, trace, inline, inferred

assert __debug__
resource.setrlimit(resource.RLIMIT_STACK,(64 << 20,resource.getrlimit(resource.RLIMIT_STACK)[1]))
root = c.here.parents[2]
work = Path(sys.argv[1]).resolve()
out = Path(mkdtemp(prefix='results-',dir=work))
print(out,flush=True)
tools = {name:work/name/'build/bin/cod-booter' for name in ('trial','base','fixed')}
tools.update(first=root/'build/bin/cod-booter',checked=root/'build/checked/bin/cod-booter')
limit = 'generic call instantiation is outside'
need = 'this scalar symbol supply is unproved'
fault = 'this checked exception must be caught'
wrong = 'operand checking failed (code 2)'
mismatch = 'operand checking failed (code 10)'
owner = 'operand checking failed (code 6)'


def prior(profile):
    installed = profile in ('first','checked')
    legacy = installed or profile=='base'
    for name,src,want in c.original():
        if legacy and name in ('Return','Inline'):
            want = ('99:26',limit) if name=='Return' else ('80:25',wrong)
        if profile=='base' and name in ('Missingtier','Missingunits'):
            # The original inferred profile silently read zero for each missing input.
            want = ([1,9,2]+c.quote(0,0,10 if name=='Missingtier' else 0)
                    +c.quote(0,int(name=='Missingunits'),2 if name=='Missingtier' else 0)+trace()[11:])
        yield name,src,want
    yield 'Unused',c.unused(),('99:19',limit) if legacy else [1]
    yield 'Prepared',c.helper(market),trace()
    for arm in ('home','away','both'):
        for typed in (False,True):
            if arm=='both' and not typed:
                continue
            yield 'Field'+arm+str(int(typed)),inline(market,arm,typed),('80:25',wrong) if legacy else trace()
    yield 'Empty',c.empty,('14:16',limit) if installed or profile=='trial' else [115]
    yield 'EmptyIdle',one(c.empty,'    behave @print(y())',''),('14:16',limit) if installed or profile=='trial' else []
    yield 'Direct',one(one(c.empty,'    action y = keep(x);\n',''),'y()','x()'),[115]
    if installed or profile=='trial':
        extra=c.empty.replace('] in G','] from (@factor) in G')
        yield 'Extra',extra,('17:1',need)
        yield 'ExtraSupply',one(extra,'    behave','    effect @factor <- 10:UInt64;\n    behave'),[115]
        yield 'ExtraErase',one(extra,'-> action[-> UInt64] from (@factor)','-> action[-> UInt64]'),('8:5',wrong)


def matrix(profile,depth,direct):
    for swapped in (False,True):
        for key,src,want in c.stages(depth,swapped):
            if profile=='base' and want is None and key.startswith('After'):
                # Record the faulty d234833 traces separately. Correct admission
                # is judged independently in both patched profiles.
                n=10 if int(key[-1])%2 else 0
                want=[1,9,2]+c.quote(1 if swapped and int(key[-1])>=4 else 0,0,n)
            yield f'D{depth}I{int(direct)}S{int(swapped)}'+key,inline(src) if direct else src,want


def checked():
    for where,entries in [('outer',[1,9]),('tier',[1,9,2,10]),('units',[1,9,2,10,115])]:
        for depth in (0,1,2):
            tag = where+str(depth)
            yield tag+'Throw',c.failure(where,depth),entries+[33,77,41]
            yield tag+'Pass',c.failure(where,depth,fire=False),entries+[33]+trace()[len(entries):7]
            line=88 if where=='outer' else 93
            offset=11 if depth else 0
            col=21 if where=='outer' else 17
            yield tag+'Unhandled',c.failure(where,depth,False),(f'{line+offset}:{col}',fault)
            yield tag+'Select',c.failure(where,depth,False,True),((f'{line+offset-1}:{col}',fault) if where=='outer' else [1,9,2,41])
    for fire in (False,True):
        code = c.two_faults(fire)
        yield 'Two'+str(fire),code,[1,9,22,66,41] if fire else [1,9,22,2,10,115,33,77,41]
        yield 'NoOuter'+str(fire),one(code,'catch (marketError:const MarketError) { behave @print(marketError.n) }',''),('102:21',fault)
        yield 'NoInner'+str(fire),one(code,'catch (amountError:const Check) { behave @print(amountError.n) }',''),('107:17',fault)


def nested(profile):
    for depth in (1,2,8):
        yield f'Cold{depth}',c.ignore(depth),[1,7]
        yield f'Full{depth}',through(market,depth),trace()
    yield 'Pair',c.named_pair(market),trace()
    yield 'InlinePlan',c.direct_plan(),trace()
    yield 'ThirdLayer',c.extra_depth(),('69:12',limit)
    first=through(market,1)
    yield 'EffectfulBody',one(first,'    return plan','    behave @print(5:UInt64); return plan'),('96:27','this generic method has no completed body')
    yield 'Written',one(first,'action chooseMarket = keep(plan);',
                        'action chooseMarket:[-> action[-> UInt64] from (@tier,@units,@print) in g] from (@market,@print) in g = keep(plan);'),('96:5',limit)
    yield 'ChangedResult',one(first,'-> action[-> action[-> A] throwing X from F','-> action[-> action[-> bool] throwing X from F'),('96:27',mismatch)
    yield 'OmitChecked',one(c.failure('units',1),'-> action[-> action[-> A] throwing X from F',
                            '-> action[-> action[-> A] from F'),('93:27',mismatch)
    yield 'BothSwapped',one(c.two_faults(False),'-> action[-> action[-> A] throwing X from F in G] throwing Y',
                            '-> action[-> action[-> A] throwing Y from F in G] throwing X'),('96:32',mismatch)
    for name,src in [('NoAmount',first),('NoAmountHelper',c.helper(first)),('NoAmountPair',c.named_pair(market))]:
        yield name,one(src,'    effect @units <- count;\n',''),None
    yield 'NoTier',one(first,'    effect @tier <- code;\n',''),None
    yield 'NoMarket',one(first,'    effect @market <- 0:UInt64;\n',''),None
    yield 'Plan',through(market.split('    # Execute just')[0]+end,2),[1]
    text=through(market,2)
    yield 'Early',through(market.split('    # The saved plan still')[0]+end,2),[1,9,2]
    for width in (32,64):
        yield 'Move'+str(width),c.move(2,width),trace(price=119)[:3]+c.quote(0,0,10,119)+trace(price=119)[7:]
    yield 'Escaping',c.escape(2),('103:5','operand checking failed (code 5)')
    yield 'Crossed',one(inline(text),'    const ref catalog = make Catalog in g',
                       '    own region o:Shop <- make region {};\n    const ref catalog = make Catalog in o'),('91:25',owner)
    yield 'Exits',one(text,'-> action[-> action[-> A] throwing X from F in G] throwing Y',
                      '-> action[-> action[-> A] throwing Y from F in G] throwing X'),('96:32',mismatch)
    if profile=='trial':
        yield 'Contract',c.shifted(text),('96:32',mismatch)
        yield 'Erase',one(text,'-> action[-> action[-> A] throwing X from F','-> action[-> action[-> A] throwing X'),('96:32',mismatch)
        yield 'FieldErase',one(inline(market),'action home:[-> UInt64] from (@tier, @print, @units)',
                              'action home:[-> UInt64] from (@tier, @print)'),('80:25',wrong)
        yield 'PrepareErase',one(text,'from (@tier, @print, @units) in G where [owner G]',
                                'from (@tier, @print) in G where [owner G]'),('36:5',mismatch)


def jobs():
    for profile in tools:
        modified=profile in ('trial','fixed')
        yield from ((profile,*row) for row in prior(profile))
        yield from ((profile,*row) for row in matrix(profile,0,False))
        if modified:
            for depth,direct in ((1,False),(2,False),(2,True)):
                yield from ((profile,*row) for row in matrix(profile,depth,direct))
            for depth in (0,2):
                for swapped in (False,True):
                    yield from ((profile,*row) for row in c.live_only(depth,swapped))
            yield from ((profile,*row) for row in checked())
            yield from ((profile,*row) for row in nested(profile))


def check(job):
    profile,name,text,want=job
    tool = tools[profile]
    if profile in ('base','fixed'):
        text = inferred(text)
    folder = out/profile/name
    folder.mkdir(parents=True)
    source = folder/'Client.cod'
    source.write_text(text)
    providers = folder/'providers'
    providers.mkdir()
    if want is None:
        want=(f'{len(text.splitlines())}:1',need)
    rejected = isinstance(want,tuple)
    for mode in ('--check-declarations','--emit-c-provider','--run'):
        args=[tool,mode,source]
        if mode=='--emit-c-provider':
            args.append(providers)
        p=run(args,text=True,capture_output=True,timeout=45)
        (folder/mode).write_text(str(p.returncode)+'\n'+p.stdout+p.stderr)
        why = profile,name,mode,want,p.returncode,p.stdout,p.stderr
        if rejected:
            site,message = want
            assert p.returncode in (1,2,8) and not p.stdout and f':{site}: error: {message}' in p.stderr,why
            assert not list(providers.iterdir()),why
        else:
            assert p.returncode==0 and not p.stderr,why
            if mode=='--run':
                assert p.stdout.split()==list(map(str,want)),why
            elif mode=='--emit-c-provider':
                assert {file.name for file in providers.iterdir()}=={'cod_providers.c','cod_providers.h'},why
    return profile,'stop' if rejected else 'run'


if __name__=='__main__':
    suite=list(jobs())
    assert len(set((row[0],row[1]) for row in suite))==len(suite)
    with ThreadPoolExecutor(int(os.environ.get('JOBS','4'))) as pool:
        result=Counter(pool.map(check,suite))
    print(result,len(suite)*3,'commands')
