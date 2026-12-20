"""Format the CoD reader's numeric trace in UTF-8 using byte offsets."""
import json
import subprocess
import sys
from pathlib import Path


def render(source, number):
    def site(first, past):
        assert 0 <= first < past <= len(source)
        return f'{source[first:past].decode("utf-8")}@{first}..{past}'

    def tree(kind):
        if kind == 5:
            at = number()
            offset, label = next(diagnostics)
            assert at == offset and label == "term"
            gaps.append(f"expected {label} at {at}")
            return f"missing@{at}"
        first, past = number(), number()
        if kind == 3:
            return f"group@{first}..{past}({tree(number())})"
        token = site(first, past)
        if kind == 1:
            return token
        if kind == 2:
            stop = number()
            arguments = []
            while child := number():
                arguments.append(tree(child))
            return f"{token}({','.join(arguments)})@{stop}"
        assert kind == 4
        declaration = number()
        return f"({tree(number())} {token}#{declaration} {tree(number())})"

    def failure():
        offset, items = number(), []
        while kind := number():
            text = bytes(number() for _ in range(number())).decode("utf-8")
            # Normalize the public loop's close label to the literal in the paper.
            if text == "closing parenthesis":
                text, kind = ")", 1
            items.append((kind, json.dumps(text, ensure_ascii=False) if kind == 1 else text))
        return offset, ", ".join(text for _, text in sorted(items))

    diagnostics = iter([failure() for _ in range(number())])
    successes = number()
    while (kind := number()) != 9:
        first, past, old, end, rank, direction = (number() for _ in range(6))
        if kind < 3 or kind == 7:
            successes -= 1
        else:
            at, expected = next(diagnostics)
            assert first == at
        if kind in (0, 7):
            gaps = []
            value = tree(number())
            assert bool(gaps) == (kind == 7)
            if gaps:
                print("invalid", value, *gaps, sep=" | ")
            else:
                print("tree", value)
        elif kind == 1:
            print("define", site(first, past), ("Lft", "Rgt", "Non")[direction], rank)
        elif kind in (2, 4):
            print("reuse" if kind == 2 else "error conflict", site(first, past), "original", site(old, end))
        elif kind == 3:
            print("error unknown", site(first, past))
        elif kind == 5:
            print("error ambiguous", site(first, past), "after", site(old, end))
        else:
            assert kind == 6
            print("error at", at, "expected", expected)
    assert successes == 0 and next(diagnostics, None) is None


executable, *files = sys.argv[1:]
trace = iter(map(int, subprocess.check_output([executable, *files]).split()))
for path in files:
    render(Path(path).read_bytes(), trace.__next__)
assert next(trace, None) is None
