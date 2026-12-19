"""Validate every published row against its source after parser scratch closes."""
from pathlib import Path
import subprocess
import sys

plain, moved, tmp = map(Path, sys.argv[1:])
renderer = Path(__file__).resolve().parents[1] / "operator-declarations/render.py"


def expected(kind, count):
    src = ""
    rows = []
    if kind == "declared":
        src = "infixl 6 (+)\n"
        rows.append("define +@10..11 Lft 6")
    for _ in range(count):
        n = len(src)
        if kind == "calls":
            src += "f(a,b,g(x,y),c,z)\n"
            rows.append(f"tree f@{n}..{n+1}(a@{n+2}..{n+3},b@{n+4}..{n+5},"
                        f"g@{n+6}..{n+7}(x@{n+8}..{n+9},y@{n+10}..{n+11})@{n+12},"
                        f"c@{n+13}..{n+14},z@{n+15}..{n+16})@{n+17}")
        elif kind == "groups":
            src += "g((a),b)\n"
            rows.append(f"tree g@{n}..{n+1}(group@{n+2}..{n+5}(a@{n+3}..{n+4}),b@{n+6}..{n+7})@{n+8}")
        else:
            src += "x + y\n"
            if kind == "unknown":
                rows.append(f"error unknown +@{n+2}..{n+3}")
            else:
                rows.append(f"tree (x@{n}..{n+1} +@{n+2}..{n+3}#10 y@{n+4}..{n+5})")
    if kind != "unknown":
        n = len(src)
        src += "ok()\n"
        rows.append(f"tree ok@{n}..{n+2}()@{n+4}")
    return src, rows


for kind, n in (("calls", 12), ("unknown", 12), ("unknown", 18), ("declared", 12),
                ("calls", 250), ("declared", 250), ("groups", 150), ("calls", 600)):
    src, rows = expected(kind, n)
    path = tmp / f"{kind}-{n}.input"
    path.write_text(src)
    for exe in (plain, moved):
        r = subprocess.run([sys.executable, renderer, exe, path], capture_output=True, text=True, timeout=30)
        actual = r.stdout.splitlines()
        if r.returncode or actual != rows:
            first = next((i for i, pair in enumerate(zip(actual, rows)) if pair[0] != pair[1]),
                         min(len(rows), len(actual)))
            raise SystemExit(f"{exe.name} {kind} {n} reached {len(actual)}/{len(rows)} rows, "
                             f"first difference {first}: {actual[first:first+1]} vs {rows[first:first+1]}\n{r.stderr[-500:]}")
        moves = r.stderr.splitlines().count("move")
        if exe == moved and not moves:
            raise SystemExit(f"movement control did not grow: {kind} {n}")
    print(kind, n, len(rows), "rows matched twice,", moves, "forced moves", flush=True)
