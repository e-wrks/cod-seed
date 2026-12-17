"""Finite identity check from #77. This does not call the compiler."""
from itertools import product


def partitions(prefix=(0,)):
    if len(prefix) == 4:
        yield prefix
        return
    for label in range(max(prefix) + 2):
        yield from partitions(prefix + (label,))


def subsets(classes):
    for mask in range(1, 16):
        yield {label for index, label in enumerate(classes) if mask & (1 << index)}


pairs = independent = histories = equal = separate = 0
for classes in partitions():
    for left, right in product(subsets(classes), repeat=2):
        pairs += 1
        owners = left | right
        assert (len(owners) == 1) == (len(left) == 1 and left == right)
        independent += len(owners) == 1
        for a,b,c in product(owners, repeat=3):
            histories += 1
            equal += a == b
            separate += a == b and a != c
assert (pairs,independent,histories,equal,separate) == (3375,549,44187,17171,9938)
print('model',pairs,independent,histories,equal,separate)
