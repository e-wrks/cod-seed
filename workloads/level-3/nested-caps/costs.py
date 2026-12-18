"""Measure the emitted clients independently from the private compiler."""
import sys
from subprocess import run
from catalog import here,v,draft,installed,fixed,catalog_formal,marked,moved,another

sys.path.insert(0,str(here.parent/'cap-reentry'))
from measure import observe,procedures


def compiler(profile):
    sizes=run(['size','-A',v.tools[profile]],check=True,capture_output=True,text=True).stdout
    return next(int(row.split()[1]) for row in sizes.splitlines() if row.startswith('.text '))


for stage in ('first','checked'):
    for label,src in [('Concrete',fixed),('Inferred',installed)]:
        requests=observe(stage,label,src,[238,150])
        assert requests==((3,48) if label=='Concrete' else (5,81))
    for width in (32,64):
        observe(stage,'Inferred'+str(width),moved(marked(installed),width),[1,10,10,119,238,75,150],True)

v.tools['trial']=v.tools['develop']
print('compiler .text',compiler('candidate'),compiler('develop'))
for tool in ('candidate','trial'):
    assert observe(tool,'DirectCatalog',catalog_formal(),[238,150])==(3,48)
assert observe('trial','Catalog',draft,[238,150])==(3,48)
base=procedures('Catalog')
observe('trial','Freight',another(),[21,238,150])
extended=procedures('Freight')
assert len(base)==5 and len(extended)==7
helpers=[size for size,calls in base if calls==2]
assert len(helpers)==2 and helpers==[size for size,calls in extended if calls==3]
for width in (32,64):
    observe('trial','Catalog'+str(width),moved(marked(draft),width),[1,10,10,119,238,75,150],True)
