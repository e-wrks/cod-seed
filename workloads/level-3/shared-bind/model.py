"""Finite predictions for #77. Cursor and commitment are independent."""
from itertools import product


def schedules():
    for length in (1, 2):
        for letters in product('abr', repeat=length):
            for switches in product((False, True), repeat=3):
                yield (''.join(letters), *switches)


def recognize(text, empty, suffix, rewind):
    visits = [10]
    bit = text.startswith('b') and not empty
    if not text.startswith('a'):
        visits.append(30 if empty else 20)
    if not empty and text.startswith('r'):
        return visits + [60, 0, 1, 1]
    i = int(bit or text.startswith('a'))
    visits.append(40 + i)
    if text[i:] and text[i] == 'r':
        i += 1
        visits.extend([50 + i, 7 if bit else 0])
        if not suffix:
            return visits + [0, i, int(bit)]
        visits.append(70 + i)
        expected = 'y'
    else:
        expected = 'r'
    if not i or rewind:
        return visits + [60, 0, 1, 1]
    return visits + [1, i, 88, i, ord(expected)]


def sequence(text, empty, suffix, rewind, *, scalar=False, first=True, second=True):
    visits = []
    cursor = 0
    consumed = False
    ok = False

    def match(byte, mark):
        nonlocal cursor, consumed, ok
        visits.append(mark + cursor)
        ok = text.startswith(byte, cursor)
        consumed = ok and bool(byte)
        if ok:
            cursor += len(byte)
        return ok

    flag = False
    if not match('a', 10):
        if empty:
            match('', 30)
        else:
            flag = match('b', 20)
    if ok or scalar:
        prior = consumed
        number = 7 if match('r', 40) and flag else 0
        consumed |= first and prior
        if ok or scalar:
            prior = consumed
            match('', 50)
            visits.append(number)
            consumed |= second and prior
            flag = number != 0
    if ok and suffix:
        prior = consumed
        match('y', 70)
        consumed |= prior
    if not ok and rewind:
        cursor = 0
        consumed = False
    if not ok and not consumed:
        visits.append(60 + cursor)
        ok = cursor < len(text)
        if ok:
            cursor += 1
            consumed = flag = True
    code = (0 if consumed else 2) + int(not ok)
    return visits + [code, cursor, int(flag) if ok else 88]


def check():
    counts = [0, 0, 0]
    for case in schedules():
        expected = recognize(*case)
        assert sequence(*case) == expected[:len(sequence(*case))], case
        for i, change in enumerate((dict(scalar=True), dict(first=False), dict(second=False))):
            seen = sequence(*case, **change)
            counts[i] += seen != expected[:len(seen)]
    print('96 predictions, scalar and lost commitment differences', counts)
    assert counts == [68, 18, 21]
