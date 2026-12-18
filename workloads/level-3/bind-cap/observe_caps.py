"""Compare costs on the same booter and link separate observer clients."""
from callers import bp,use,loans,width,pick,fee,nominal,one
from observe import link
import widths as wb

cap=use('Observed')
abstract=use('Nominal',nominal)
for name,text,original,outcome in (
    ('Byte',width,wb.client,wb.outputs),
    ('Loan',pick,loans.client,loans.normal),
    ('Fee',fee,one(fee,'proc demo()',wb.relations+'proc demo()'),'42 3 141 400 3')
):
    old=link(abstract,'Typed'+name,original,outcome)
    new=link(cap,name,text,outcome)
    assert old==new,(name,old,new)
    print(name,'same procedures and reservations',old==new)

marked=wb.observing(width)
link(cap,'Widths',marked,wb.outputs,[1,10,11,21,10,11,20,12,20])
link(cap,'IdleWidths',one(marked,wb.calls,wb.idle),'7',[1])
link(cap,'AbortWidths',wb.marker_failure(marked),'91 41',[1,10,11])
link(cap,'Counters',loans.mark(pick),loans.normal,[1,10,11,20,1,10,11,30])
link(cap,'IdleCounters',loans.mark(one(pick,loans.invoke,'')),'41 49 41 49',[1,1])
link(cap,'AbortCounters',loans.cancel(loans.mark(pick)),'91 41 49 49 91 41 49 49',[1,10,11]*2)
for width_bits in (32,64):
    link(cap,'Growth'+str(width_bits),bp.move(pick,width_bits,loans.invoke),loans.normal,moves=2)
