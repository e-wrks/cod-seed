#!/bin/bash
# From the primary root. Keep the historical driver and its input clauses intact.
set -euo pipefail
ulimit -s 65536
tool=$(realpath "$1")
l=workloads/level-3
python3 - "$tool" <<'PY'
from pathlib import Path
import sys
p = Path('workloads/level-3/scoped-unification/check.py').resolve()
src = p.read_text()
old = "('read(it)', 'read(it) where ' + clause)), '41')"
new = """('read(it)', 'read(it) where ' + clause)), '41',
                fail='label each explicit argument' if clause == '[n,s,p]' else None)"""
assert src.count(old) == 1
src = src.replace(old, new)
old = "('read(it)', 'read(it) where ' + clause)), fail='code 9')"
new = """('read(it)', 'read(it) where ' + clause)),
                fail='supplies a parameter more than once' if clause == '[s -> S,s -> S]' else 'no parameter with this label')"""
assert src.count(old) == 1
exec(compile(src.replace(old, new), str(p), 'exec'), {'__file__': str(p)})
PY
bash "$l/scoped-unification/moves.sh" "$tool"
bash "$l/action-invocation-labels/moves.sh" "$tool"
python3 "$l/overload-selection/check.py" "$tool"
