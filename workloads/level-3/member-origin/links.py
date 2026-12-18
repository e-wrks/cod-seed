"""Observe entry counts independently of the marker in the method."""
from members import installed, aliases, prepare, base, final, quote, inner, one, idle, trace, audit_trace, repeat, receipt
import quotes
import observe

observe.prepare = prepare


def marked(text):
    text = one(text,'region Shop','proc "C" mark(n:UInt64) -> UInt64;\nregion Shop')
    text = one(text,'    behave @print(19','    mark(20:UInt64):void;\n    behave @print(19')
    return one(text,receipt,receipt+'    mark(1:UInt64):void;\n')


if __name__=='__main__':
    observe.link(installed[1],'Installed',aliases,trace)
    observe.link(base,'Previous',quotes.quote,quotes.trace)
    exact = observe.link(final,'Literal',quote,trace)
    assert exact == observe.link(final,'Repeated',repeat(quote),trace)
    observe.link(final,'Cold',marked(idle(quote)),'',[1])
    observe.link(final,'Three',marked(quote),trace,[1,20,20,20])
    observe.link(final,'Independent',marked(inner(quote,'Audit')),audit_trace,[1,20,20,20])
