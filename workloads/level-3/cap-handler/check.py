"""Require every rejection to leave the provider directory empty."""
from subprocess import run
from handlers import (here, v, one, stops, draft, earlier, fixed, dual, basic, without,
                      uses, imported, rejects, bad_cap, no_handler, outside, cleanup_proc, site)


def controls():
    active=(here.parents[1]/'level-2/callback-transfers/Active.cod').read_text()
    for profile in ('first','checked'):
        yield profile,'Active',active,[41,42,99]
        yield profile,'Proposed',draft,('4:5','source read failed (code 25)')
    yield 'reference','EarlierStop',draft,('13:12',v.limit)
    for profile in ('reference','trial'):
        constant=one(without(draft),'return p()','return 0:UInt64')
        yield profile,'UnusedFormal',constant,[0,0,0,1]
        yield profile,'ConcreteDirect',fixed(draft),basic
        yield profile,'ConcreteBoth',dual(draft),basic


def clients(profile):
    installed=profile in ('first','checked')
    src=earlier if installed else draft
    for job in uses(src,installed):
        yield profile,*job
    for name,text in imported(src):
        if 'One' in name:
            want=basic
        elif name.endswith('Outer'):
            want=rejects(text)
        else:
            want=bad_cap(text,installed)
        yield profile,name,text,want


def verify(jobs):
    rows=list(jobs)
    stops.reproduce(rows)
    for profile,name,src,want in rows:
        if not isinstance(want,tuple):
            continue
        for mode in ('--check-declarations','--emit-c-provider','--run'):
            log=(v.out/profile/name/mode).read_text()
            if want[1]==no_handler:
                origin='One' if 'TwoOuter' in name else 'Client'
                assert f"{origin}.cod::@reject')" in log,log
            elif want[1]==outside:
                assert 'related location' in log,log


def procedure_limit():
    # Keep the distinct checker and lowering limits of a second named
    # procedure symbol in cleanup. Neither checks admission of that need.
    for tool in ('checked','trial'):
        text=cleanup_proc(earlier if tool=='checked' else draft)
        folder=v.out/tool/'Procedure'
        folder.mkdir()
        source=folder/'Client.cod'
        source.write_text(text)
        providers=folder/'providers'
        providers.mkdir()
        for mode in ('--check-declarations','--emit-c-provider','--run'):
            args=[v.tools[tool],mode,source]
            if mode=='--emit-c-provider':
                args.append(providers)
            result=run(args,text=True,capture_output=True,timeout=45)
            (folder/mode).write_text(str(result.returncode)+'\n'+result.stdout+result.stderr)
            if mode=='--run':
                at=site(text,'behave @mark()')
                message='native lowering failed (code 1)'
            else:
                at=site(text,'@mark())')
                message='scoped symbolic procedure checking is outside'
            assert result.returncode in (1,2,8) and not result.stdout,result
            assert f':{at}: error: {message}' in result.stderr,result
            assert not list(providers.iterdir())
    print('Procedure symbol limit, 6 commands')


if __name__=='__main__':
    verify(controls())
    for tool in ('first','checked','trial'):
        verify(clients(tool))
    procedure_limit()
