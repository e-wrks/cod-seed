"""Both private profiles can parse a cap binder. Neither calls an unknown cap."""
from offers import quotes, v, stops
from clients import earlier, basic, propagation, identity


def cases():
    for tool,label,text,want in earlier():
        if tool=='reference' and label=='Sample':
            want=[230,1150]
        yield tool,label,text,want
    for name,text,want in [*basic(),*propagation(),*identity()]:
        if name=='Generic':
            want=('17:12',v.limit)
            yield 'reference',name,text,want
        yield 'trial',name,text,want


stops.reproduce(cases())
