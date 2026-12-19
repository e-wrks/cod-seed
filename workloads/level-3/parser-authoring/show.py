"""Show the first of two verified runs using the reader's byte spans."""
from pathlib import Path
import sys
import unicodedata

source = Path(sys.argv[1]).read_bytes()


def show(row):
    kind, *fields = row.split(" | ")
    if kind == "error":
        return f"error at {fields[0]}"
    _, _, start, stop, first, past = map(int, fields)
    name = source[start:stop].decode()
    value = source[first:past].decode()
    if kind == "frame":
        return f"{name} = {value!r}"
    return f"{name} -> {value}"


def column(text, width):
    extra = sum(unicodedata.east_asian_width(c) in "WF" for c in text)
    return text.ljust(width - extra)


print(f"{'Input':26} {'Four rules':20} {'Add copy':20} Reference first, limit 3")
columns = [Path(path).read_text().splitlines() for path in sys.argv[2:]]
for i, line in enumerate(source.decode().splitlines()):
    before, copy, limited = (show(rows[i]) for rows in columns)
    print(column(line, 26), column(before, 20), column(copy, 20), limited)

for error in sorted({r for rows in columns for r in rows if r.startswith("error")},
                    key=lambda r: int(r.split(" | ")[1])):
    _, offset, *items = error.split(" | ")
    reason = items[0][1:] if items[0].startswith("!") else "expected " + " or ".join(items)
    print(f"  byte {offset}  {reason}")
