"""Link the proposed, installed and concrete objects on the same runtime."""
import sys
from composition import (here, draft, earlier, base, concrete, extracted, trace,
                         order, both, expected)

sys.path.insert(0,str(here.parent/'cap-reentry'))
from measure import observe, procedures


if __name__=='__main__':
    initial=observe('checked','Earlier',earlier,base)
    for profile,name,text,want in (
            ('checked','Extracted',extracted(),base),
            ('checked','Marked',trace(earlier),expected(marked=True)),
            ('trial','Concrete',concrete(),base),
            ('trial','Order',draft,base),
            ('trial','Trace',trace(draft),expected(marked=True)),
            ('trial','Equal',trace(order(draft,amount=0)),expected(amount=0,marked=True)),
            ('trial','Five',both(draft),base+[5]),
            ('trial','Nine',both(draft,9),base+[99])):
        assert observe(profile,name,text,want)==initial
        if profile=='trial':
            records=procedures(name)
            if name=='Concrete':
                assert len(records)==13
                copies=records
            elif name=='Order':
                assert len(records)==8
                # The two calls in feed and guard share one run.
                # Each wrapper has one inner and two outer call sites.
                shared_run, = [size for size,count in records if count==2]
                wrappers=[size for size,count in records if count==3]
                assert len(wrappers)==2
                assert sorted(k for size,k in copies if size==shared_run)==[1,1,2]
                for wrapper in wrappers:
                    assert sorted(k for size,k in copies if size==wrapper)==[1,2]
            elif name in ('Five','Nine'):
                assert (shared_run,3) in records
