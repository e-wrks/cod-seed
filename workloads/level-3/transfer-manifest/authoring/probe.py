"""Print the observer's actual cursors, offsets and payload bytes in Probe.hs order."""
import sys

numbers = iter(map(int, sys.stdin))
names = ("short-head through-bracket alias bad-count bad-count-wide short-body "
         "short-body-wide complete complete-wide zero space three-bytes overflow "
         "trailing-rule trailing-statement")
for name in names.split():
    cursor, kind = next(numbers), next(numbers)
    if kind == 0:
        result = "fallback"
    elif kind == 1:
        result = f"committed {next(numbers)}"
    elif kind == 2:
        result = "accepted"
    else:
        assert kind == 3
        first, past = next(numbers), next(numbers)
        assert first <= past == cursor
        data = ",".join(str(next(numbers)) for _ in range(first, past))
        result = f"payload {first}..{past} [{data}]"
    print(name, result, "cursor", cursor)
assert next(numbers, None) is None
