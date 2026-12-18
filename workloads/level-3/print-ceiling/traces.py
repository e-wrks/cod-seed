"""Reuse historical generators and require both cap identity and actual output."""
from pathlib import Path
import re
import sys

level = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(level/name) for name in ('cap-handler','handler-order','fallback-entry','cap-reentry')]
import handlers as h
import composition as order
import calls as fall
import bundles
import offers
import orders

h.v.tools['before'] = h.v.work/'base/build/bin/cod-booter'
h.v.tools['after'] = h.v.work/'final/build/bin/cod-booter'


def changed(name,text,expected):
    yield 'before',name,text,expected
    yield 'after',name,text,h.bad_cap(text,False)


def instrumented():
    # Compare the cost of separate, explicitly traced clients. Leave the
    # application declarations and their existing presentations unchanged.
    for name,text,want in fall.extras(fall.draft,True):
        if name.endswith(('Entered','NoEntry','MarkedCancel')):
            yield name,text,want,'saved',('Reader','NeedsToken')
    for name,text,want in offers.additional():
        if name in ('Marks','ColdMarks'):
            yield name,text,want,'price',('Pricing','Ordinary')
    for name,text,want in orders.ceilings():
        if name in ('Entered','Cold'):
            yield 'Charge'+name,text,want,'item',('Items','Freight')
    for name,text,want in bundles.schedules(lambda src:src):
        if name in ('InvoiceTrace2','InvoiceCold2','EstimateTrace2','EstimateCold2'):
            caps = ('Price','Ordinary') if 'Estimate' in name else ('Price',)
            yield name,text,want,'x',caps


def traced(text,name):
    # Rename the instrumented contract and account for the extra output.
    text = re.sub(r'\b'+name+r'\b','Traced'+name,text)
    decl = next(line for line in text.splitlines() if line.startswith('cap Traced'+name))
    revised = decl.replace(');',', @print);') if '(' in decl else decl[:-1]+' with (@print);'
    return h.one(text,decl,revised)


def runs():
    for label,text,want,action,caps in instrumented():
        yield 'before',label,text,want
        binding = next(line.strip() for line in text.splitlines()
                       if line.startswith('    action '+action+':') and ' = ' in line)
        yield 'after',label,text,(h.site(text,binding),h.outside)
        for cap in caps:
            text = traced(text,cap)
        yield 'after',label+'Repaired',text,want
    for name,text,want in h.uses(h.draft,False):
        if name == 'TraceBare':
            yield from changed(name,text,want)
            for marker in (10,20):
                single = h.one(text,f'    defer {{ behave @print({marker}:UInt64) }};\n','')
                left = 30-marker
                values = [n for n in want if n!=marker]
                yield from changed(f'Only{left}',single,values)
                repaired = h.one(single,'cap Ordinary;','cap Traced with (@print);').replace(
                    'with Ordinary in g','with Traced in g')
                yield 'after',f'Traced{left}',repaired,values
        else:
            yield 'after',name,text,want
    for name,text,want in order.schedules(order.draft):
        yield 'after','Order'+name,text,want
    for name,text,want in fall.schedule(fall.draft):
        yield 'after','Fallback'+name,text,want


if __name__=='__main__':
    h.stops.reproduce(runs())
