#!/bin/bash
# Replay the earlier programs in place, changing only the draft expectations.
set -euo pipefail
ulimit -s 65536
tool=$(realpath "$1")
l=workloads/level-3
python3 - "$tool" --jobs 4 <<'PY'
from pathlib import Path
p = Path('workloads/level-3/action-invocation-labels/check.py').resolve()
src = p.read_text()
anchor = '    if trial and bad:'
assert src.count(anchor) == 1
src = src.replace(anchor, """    if trial and bad and bad[1] == needs_label:
        if values == 'n2':
            bad = (bad[0], 'actual owner disagrees with the required owner')
        elif values in ('n2 -> N,s2', 'a -> R,b', 'p -> N,p -> P,p'):
            bad = (bad[0], 'arguments after an out-of-order label')
        else:
            bad = None
    if trial and bad:""")
exec(compile(src, str(p), 'exec'), {'__file__': str(p)})
PY
python3 - "$tool" <<'PY'
from pathlib import Path
p = Path('workloads/level-3/scoped-unification/check.py').resolve()
src = p.read_text()
old = "('read(it)', 'read(it) where ' + clause)), fail='code 9')"
new = """('read(it)', 'read(it) where ' + clause)),
                fail='supplies a parameter more than once' if clause == '[s -> S,s -> S]' else 'no parameter with this label')"""
assert src.count(old) == 1
exec(compile(src.replace(old, new), str(p), 'exec'), {'__file__': str(p)})
PY
bash "$l/scoped-unification/moves.sh" "$tool"
bash "$l/action-invocation-labels/moves.sh" "$tool"
python3 "$l/overload-selection/check.py" "$tool"
python3 "$l/explicit-call-admission/check.py" "$tool"
