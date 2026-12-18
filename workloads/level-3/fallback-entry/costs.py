"""Compare object text, reservation counts and linked entry order."""
from subprocess import run
import sys
from calls import here, v, earlier, draft, returning, receipt, split, supply, cleanup, cancel, constant

sys.path.insert(0,str(here.parent/'cap-reentry'))
from measure import observe

v.tools['candidate']=v.work/'candidate/build/bin/cod-booter'


def compiler(profile):
    sizes=run(['size','-A',v.tools[profile]],check=True,capture_output=True,text=True).stdout
    return next(int(row.split()[1]) for row in sizes.splitlines() if row.startswith('.text '))


def section(profile,label):
    path=v.out/(profile+label)
    run(['objcopy','--dump-section','.text=body','client.o','copy.o'],cwd=path,check=True)
    return (path/'body').read_bytes()


if __name__=='__main__':
    print('compiler .text',compiler('trial'),compiler('candidate'))
    for tail in (False,True):
        label='Transfer' if tail else 'Ordinary'
        text=returning(draft,tail)
        want=receipt(tail)
        earlier_requests=observe('checked',label,returning(earlier,tail),want)
        for profile in ('trial','candidate'):
            assert observe(profile,label,text,want)==earlier_requests
        assert section('trial',label)==section('candidate',label)
        observe('candidate',label+'Other',split(text),want)
        observe('candidate',label+'Cancelled',text.replace(cleanup,cancel),receipt(tail,cancelled=True))
        observe('candidate',label+'Empty',constant(supply(text,None),True),receipt(tail,3) if tail else [20,0,30,29,903])
    observe('candidate','Covered',supply(returning(draft,False),None),receipt(False))
