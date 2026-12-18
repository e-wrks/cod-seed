"""Run the published examples and all invocation comparisons in three modes."""
from subprocess import run
from orders import (v, one, stops, early, matrix, draft, concrete, scope_controls, controls,
                    identity, ceilings, totals, retained, installed_generic, single, overlapping)
from offers import cap_error, later


def cases():
    yield from early()
    for profile in ('first','checked'):
        yield profile,'EffectParameter',installed_generic(),('19:21','this generic method has no completed body')
    for profile in ('reference','trial'):
        yield profile,'Concrete',concrete(),totals
    for rows in (matrix(draft,False),scope_controls(draft,False),controls(),identity(),ceilings(),retained(),overlapping()):
        for row in rows:
            yield 'trial',*row
    for name,expr,clause,site in (
        ('OtherRole','charge(goods)','B,G','21:21'),
        ('FixedRole','charge(goods)','Items,G','21:21'),
        ('Outer','order(item,box)','Freight,Items,g','38:19'),
    ):
        bad=one(draft,expr,expr+' where ['+clause+']')
        yield 'trial',name,bad+later,(site,cap_error)


def overload_limit():
    # Here the overloaded family is charge itself. This earlier profile
    # stop has different locations in checking and direct hosting.
    report='ordinary method family is outside the supported compiler profile'
    sibling='proc charge(n:bool) -> UInt64 { return @audit }\n'
    for i,before in enumerate(('proc charge','proc order')):
        src=one(draft,'region Shop','val symbol @audit:UInt64;\nregion Shop')
        folder=v.out/'trial'/('Overloaded'+str(i))
        folder.mkdir()
        provider=folder/'providers'
        provider.mkdir()
        srcfile=folder/'Client.cod'
        srcfile.write_text(single(one(src,before,sibling+before)))
        for mode in ('--check-declarations','--emit-c-provider','--run'):
            args=[v.tools['trial'],mode,srcfile]
            if mode=='--emit-c-provider':
                args.append(provider)
            p=run(args,capture_output=True,text=True,timeout=45)
            (folder/mode).write_text(str(p.returncode)+'\n'+p.stdout+p.stderr)
            site=f'{15-i}:1' if mode=='--run' else '23:21'
            assert p.returncode in (1,2,8) and not p.stdout and f':{site}: error: {report}' in p.stderr,p
            assert not list(provider.iterdir())
    print('Overloaded generic helper limits, 6 commands')


if __name__=='__main__':
    stops.reproduce(cases())
    for name in ('OtherRole','FixedRole','Outer'):
        for mode in ('--check-declarations','--emit-c-provider'):
            log=(v.out/'trial'/name/mode).read_text()
            assert log.startswith('8\n') and log.count(': error: ')==2,log
            assert log.index(cap_error)<log.index(':44:33: error: '+v.mismatch),log
    overload_limit()
