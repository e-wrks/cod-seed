"""Retain the literal callers, including the first gates before this comparison."""
from scorers import installed, schedule, base, verify, rated, literal, ordinary, direct, cold, report, answer


def controls():
    for tool in installed:
        for row in schedule(ordinary,False):
            yield tool,*row
        for name,text in [('Proposal',literal), ('List',rated)]:
            yield tool,name,text,('12:5','source read failed (code 7)')
    gate = 'generic type instantiation'
    yield base,'Proposal',literal,('21:11','source read failed (code 25)')
    yield base,'Earlier',ordinary,('12:5','generic declarations use')
    yield base,'List',rated,('29:92',gate)
    yield base,'Idle',cold(rated),('29:92',gate)
    yield base,'Direct',direct(rated),('31:92',gate)
    yield base,'Silent',report,answer


if __name__=='__main__':
    verify('installed and a60d162',controls())
