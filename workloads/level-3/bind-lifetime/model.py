"""Small timing oracle. No compiler, layout or retired address is simulated."""
from itertools import product

forms = ('view', 'parts', 'transfer', 'loan')


def trace(form, failure, move, error=None):
    events = [10]
    live = 1
    saved = live
    live = 2
    events.append(11)
    if failure in (1, 2):
        return events + [90 if failure == 1 else 91, 41]
    events.append(20)
    slot = saved
    argument = live if error == 'resample' else slot
    frozen = live
    if form != 'transfer':
        events.extend((30, 31))
        value = 10 * argument + live
    events.append(21)
    slot = 7
    live = 3
    if failure == 3:
        return events + [91, 41]
    if form == 'transfer':
        events.extend((30, 31))
        if error == 'late':
            argument = slot
        if error == 'address' and move:
            return None
        value = 10 * argument + (frozen if error == 'freeze' else live)
    if failure == 4:
        return events + [90, 41]
    if form == 'loan':
        events.append(live)
        live = 4
        value = live
    return events + [value]


def check():
    results = [trace(*args) for args in product(forms, range(5), [False, True])]
    assert len(results) == 40 and sum(t[-1] == 41 for t in results) == 32
    for bug, wrong in [('resample', 23), ('late', 73), ('freeze', 12), ('address', 13)]:
        assert trace('transfer', 0, False, bug)[-1] == wrong
    assert trace('transfer', 0, True, 'address') is None
    print('model: 40 traces, 8 published, 32 withheld')


if __name__ == '__main__':
    check()
