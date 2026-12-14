"""Project both observer formats to the statement spans and sorted expectations."""
import re
import sys


def cod(numbers):
    for tag in numbers:
        if tag:
            yield (("frame", "alias", "route")[tag - 1], *(next(numbers) for _ in range(6)))
        else:
            at = next(numbers)
            items = []
            while kind := next(numbers):
                text = bytes(next(numbers) for _ in range(next(numbers))).decode()
                items.append(('"', '', '!')[kind - 1] + text + ('"' if kind == 1 else ''))
            yield "error", at, *sorted(items)


def reference(lines):
    for line in lines:
        head, rest = line.split(" ", 1)
        if head != "invalid":
            spans = re.findall(r"Span (\d+) (\d+)", rest)
            assert len(spans) == 3
            yield ({"InlineFrame": "frame", "FrameReference": "alias", "Route": "route"}[head],
                   *(value for pair in spans for value in pair))
            continue
        at, rest = rest.split(" ", 1)
        if rest.startswith("[ErrorFail "):
            yield "error", at, "!" + rest.split('"')[1]
            continue
        items = []
        for word in re.findall('"([^"]*)"', rest.split('fromList ')[1]):
            if word.startswith("["):
                word = '"' + bytes(map(int, word.strip("[]").split(","))).decode() + '"'
            items.append(word)
        yield "error", at, *sorted(items)


rows = cod(map(int, sys.stdin)) if sys.argv[1] == "cod" else reference(sys.stdin)
for row in rows:
    print(*row, sep=" | ")
