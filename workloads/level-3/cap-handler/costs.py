"""Use the reentry observer on the same objects checked by the trial."""
import sys
from handlers import (v, here, earlier, draft, basic, fixed, dual, trace, trace_values,
                      marked, supplier)

sys.path.insert(0,str(here.parent/'cap-reentry'))
from measure import observe, procedures


if __name__=='__main__':
    reference=observe('checked','Installed',earlier,basic)
    for name,text,expected in (
            ('Direct',fixed(draft),basic),('Dual',dual(draft),basic),('Generic',draft,basic),
            ('Trace',trace(draft),trace_values(basic,True)),
            ('Local',marked(draft,public=False,covered=True),trace_values(basic,True,30)),
            ('Restored',supplier(draft),[41,1,43,77,99])):
        assert observe('trial',name,text,expected)==reference
        records=procedures(name)
        if name=="Dual":
            assert len(records)==7
            helper, = [size for size,count in records if count==3]
            assert (helper,2) in records
        if name=="Generic":
            assert len(records)==6 and (helper,5) in records
