"""Replay the previous comparison against the 4ed6c89 reference and candidate."""
from quotes import v, stops, admission

def earlier():
    for tool,label,text,want in admission.earlier():
        if tool=='reference' and label=='Sample':
            want=[230,1150]
        yield tool,label,text,want


def replay():
    for label,text,want in [*admission.basic(),*admission.propagation(),*admission.identity()]:
        if label=='Generic':
            # A cap can now be bound. Calling the parameter is a separate limit.
            yield 'reference',label,text,want
            want=('17:12',v.limit)
        yield 'trial',label,text,want


stops.reproduce(earlier())
stops.reproduce(replay())
