"""Migrate only the audited fixtures and driver literals in the 4cda96e archive."""
from collections import Counter
from pathlib import Path
import re

# Standalone comparison packages carry both a historical reader and its inputs.
# Leave them together. Active readers of earlier archives adapt their extracted copies.
active = set("""
    audit-entry-construction authored-operators borrowed-array-relay composition
    declarative fixity-expressions generic-manifest lexical-catalog-settings
    manifest-regional-slots operator-declarations reader-adapters shared-slice-reader
    sheet-method-parameters startup-tariff stored-expression-rule transfer-manifest
""".split())
counts = Counter()
clause = re.compile(r'\bwhere (\\?\[)')


def update(path, text):
    if path.name == 'check.sh' and path.parent.name == 'call-clauses':
        # Declaration-generating edits and their search patterns. All remaining
        # clauses in this driver are calls or deliberately malformed inputs.
        text = text.replace(r'where \[K <:', r'forall\[K <:').replace(
            'UInt64 where [owner there]', 'UInt64 forall[owner there]')
        text = text.replace('reject "$1" \'source read failed\'',
                            '''case "$1" in
        Old|Single|Empty) reject "$1" "generic declarations use" ;;
        *) reject "$1" 'source read failed' ;;
    esac''')
        return text
    if path.as_posix() == 'workloads/level-2/ordering-enum/check.sh':
        text = text.replace('UInt64 where/', 'UInt64 forall/').replace('$width where/', '$width forall/')

    def edit(match):
        # The only call suffixes here occur in these three groups. Include
        # both suffixes on the indexed/returned-callable discriminator.
        if (path.parent.name == 'call-clauses' or path.name in ('There.cod', 'lexical.diff')) and (
                text[:match.start()].rstrip().endswith(')')):
            counts['calls'] += 1
            return match.group()
        if path.suffix == '.md':
            return '∀' + match[1]
        counts[path.suffix] += 1
        return 'forall' + match[1]

    # forall[ occupies the same bytes as the old spelling in column-sensitive
    # fixtures. This includes CoD fragments consumed by syntax workloads.
    return clause.sub(edit, text)


for path in sorted(Path('workloads').rglob('*')):
    if not path.is_file():
        continue
    if path.parts[1] == 'level-3' and path.parts[2] not in active:
        continue
    if path.suffix not in ('.cod', '.diff', '.sh', '.md'):
        continue
    original = path.read_text()
    migrated = update(path, original)
    if migrated != original:
        path.write_text(migrated)

for path in Path('booter/docs').rglob('*.md'):
    original = path.read_text()
    migrated = update(path, original)
    if original != migrated:
        path.write_text(migrated)

# The older archives consumed here predate explicit call suffixes. Apply the
# same spelling to extracted modules and their paired unified diffs.
path = Path('workloads/level-3/pinned-clauses.py')
text = path.read_text().replace('the #65 spelling edit', 'the #82 spelling edit')
text = text.replace(r'rb"where\1[\2]"', r'rb"forall[\2]"')
path.write_text(text)
if counts != {'.cod': 1244, '.sh': 97, '.diff': 117, 'calls': 19}:
    raise SystemExit(f'unexpected fixture inventory {counts}')
print('Active input edits and preserved calls', dict(counts))
