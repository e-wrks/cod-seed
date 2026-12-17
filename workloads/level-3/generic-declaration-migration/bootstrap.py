"""Migrate declaration sites in the pinned booter sources before building."""
from pathlib import Path
import re

for source, expected in [('booter/cod', 4974), ('booter/library', 403)]:
    count = 0
    for path in sorted(Path(source).rglob('*.cod')):
        text = path.read_text()
        # These two pinned trees contain no explicit call clauses.
        result, n = re.subn(r'\bwhere \[', '∀[', text)
        if n:
            path.write_text(result)
            count += n
    if count != expected:
        raise SystemExit(f'{source} expected {expected} declaration edits, saw {count}')
    print(source, count)
