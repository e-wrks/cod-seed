"""Independent finite predictions and substitutions for the CoD timing test."""
from itertools import product


def score(bits, selected, past):
    return 100*selected + 10*bits + past[selected]


def schedules():
    for bits,chosen,following,a,b in product((1,7),range(2),range(2),(2,5,8),(2,5,8)):
        before = [a,b]
        past = before.copy()
        past[chosen] = 5
        first = score(bits,chosen,past)
        wrong_target = score(bits,following,past)
        after = past.copy()
        after[following] = 5
        second = score(7,following,after)
        live = score(bits,chosen,after)
        yield (bits,chosen,following,a,b), (first,second), (second,live), (
            first != score(7,chosen,past),
            first != wrong_target,
            first != wrong_target and past[chosen] == past[following],
            first != score(7,following,past),
            first != score(bits,chosen,before),
            second != live)


def check():
    counts = tuple(map(sum,zip(*(row[-1] for row in schedules()))))
    assert counts == (36,36,12,54,48,54), counts
    print('finite differences', *counts)
