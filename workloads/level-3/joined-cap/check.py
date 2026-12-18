"""Require all three commands to agree on each accepted trace or located stop."""
from orders_live import v,stops,old_controls,isolate,trials,changes


def baseline():
    for label,text,want in isolate():
        if label in ('BuildOnly','Read','Argument'):
            want=('37:22',v.limit)
        elif label.startswith(('Full','Only')):
            column=32 if label.endswith('Generic') else (21 if label.endswith('Direct') else 22)
            want=(f'30:{column}',v.limit)
        yield label,text,want


if __name__=='__main__':
    for stage in ('first','checked'):
        stops.reproduce((stage,*row) for row in old_controls())
    stops.reproduce(('develop',*row) for row in baseline())
    stops.reproduce(('final',*row) for row in trials())

    for name,src,want in changes():
        if name.endswith('Later'):
            first=f':{want[0]}: error: {v.wrong}'
            last=f':{len(src.splitlines())}:33: error: {v.mismatch}'
            for mode in ('--check-declarations','--emit-c-provider'):
                log=(v.out/'final'/name/mode).read_text()
                assert log.startswith('8\n') and log.count(': error: ')==2,log
                assert log.index(first)<log.index(last) and 'diagnostic coverage incomplete' in log,log
