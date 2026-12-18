"""Compare native client text, reservations and observed moves."""
import sys
from subprocess import run
from orders_live import (v,here,join,draft,concrete,private_copy,policy,answers,markers,
                         copied,reverse,alternate,moved,marked)

sys.path.insert(0,str(here.parent/'cap-reentry'))
from measure import observe,procedures


def size(profile):
    report=run(['size','-A',v.tools[profile]],check=True,text=True,capture_output=True).stdout
    return next(int(row.split()[1]) for row in report.splitlines() if row.startswith('.text '))


for stage in ('first','checked'):
    observe(stage,'Join',join,answers)
    observe(stage,'Concrete',concrete,answers)
    observe(stage,'ReverseJoin',policy(join),reverse)
    observe(stage,'ReverseCopy',policy(concrete),copied)
    for width in (32,64):
        observe(stage,'Join'+str(width),moved(marked(join),width),markers,True)
        observe(stage,'Copy'+str(width),moved(concrete,width),answers,True)

print('compiler .text',size('develop'),size('final'))
v.tools['trial']=v.tools['final']
observe('develop','Concrete',private_copy(),answers)
observe('trial','Concrete',private_copy(),answers)
observe('trial','Checkout',draft,answers)
procedures('Checkout')
observe('trial','ReverseCheckout',policy(draft),reverse)
for width in (32,64):
    observe('trial','Checkout'+str(width),moved(marked(draft),width),markers,True)
    for source in ('local','field'):
        observe('trial',source+str(width),moved(alternate(storage=source),width),[230,62,238,238,74,238],True)
