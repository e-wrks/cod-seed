"""The old explicit lists and the two literal callers are independent controls."""
from quotes import (verify, one, installed, base, quote, ordinary, cap, unit, five, old, history,
                    other, reversed_names, covered, trace, other_trace, output, rated, startup)

read = 'source read failed (code 25)'


def using(src):
    return src.replace('symbol from "./Rate.cod"','using symbol "./Rate.cod"')


def symbols(src):
    return src.replace('using symbol "std:io"','symbol from "std:io"')


def ordinary_cases():
    one_name = one(ordinary,'using symbol "std:io" @print as @out;\n','').replace('behave @out','behave @print')
    for tag,src in [('Both',ordinary),('Using',using(ordinary)),('From',symbols(ordinary)),
                    ('Reversed',reversed_names(ordinary)),('Single',one_name)]:
        yield tag,src,trace
    yield 'ReverseUsing',reversed_names(using(ordinary)),trace
    yield 'ReverseFrom',reversed_names(symbols(ordinary)),trace
    yield 'ReverseSingle',one(reversed_names(ordinary),'using symbol "std:io" @print as @out;\n','').replace(
        'behave @out','behave @print'),trace
    distinct = other(ordinary)
    yield 'Different',distinct,startup(distinct)
    yield 'TwoSupplies',one(distinct,unit,five+unit),other_trace
    yield 'Terminator',one(ordinary,'as @out;','as @out'),('3:1',read)


def original():
    yield 'Proposal',quote,('5:5',read)
    explicit = old(quote)
    yield 'Explicit',explicit,trace
    yield 'Reverse',one(explicit,'(@print,@charge)','(@charge,@print)'),trace
    yield 'Same',one(explicit,'(@print,@charge)','(@out,@rate)'),trace
    yield 'Foreign',one(other(explicit),unit,five+unit),('14:5','operand checking failed (code 186)')
    absent = one(explicit,unit,'')
    yield 'Absent',absent,startup(absent)
    bare = one(quote,cap+'\n','').replace(' with Rated','')
    yield 'Unlisted',bare,('7:1','this scalar symbol supply is unproved')


def prior():
    yield 'Quote',quote,('5:11',read)
    yield 'Output',output,('2:12',read)
    yield 'Rated',rated,('21:11',read)
    yield 'List',history(quote),trace
    yield 'Repeated',one(history(quote),'(@print,@charge)','(@print,@out,@charge,@rate,@rate)'),trace
    yield 'DifferentList',covered(other(history(quote))),('17:5','the receiver requires a symbol outside')


if __name__=='__main__':
    verify.verify('installed', ((tool,*job) for tool in installed for job in (*original(),*ordinary_cases())))
    verify.verify('f21b320', ((base,*job) for job in (*prior(),*ordinary_cases())))
