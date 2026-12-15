"""Count nonblank lines in the same prepared files that check.sh compiles."""
from difflib import SequenceMatcher
from pathlib import Path
import subprocess
import sys

control, client, edits, here = map(Path, sys.argv[1:])


def patch(root, source, reverse=False):
    with source.open('rb') as diff:
        subprocess.run(['patch', '-s', '-p1', '--fuzz=0', '-R' if reverse else '-N'],
                       cwd=root, stdin=diff, check=True)


def lines(path):
    return [line for line in path.read_text().splitlines() if line.strip()]


def report(group, paths):
    parts = [lines(path) for path in paths]
    print(group, sum(map(len, parts)), *(f'{path.stem}={len(part)}'
                                      for path, part in zip(paths, parts)))


def change(start, end):
    added = removed = 0
    for kind, a, b, c, d in SequenceMatcher(None, start, end, autojunk=False).get_opcodes():
        if kind != 'equal':
            added += d - c
            removed += b - a
    return f'{len(end)} (+{added}/-{removed})'


previous = {}
for step in ['limits', 'copy', 'reorder']:
    patch(control, edits / f'{step}.diff')
    if step != 'limits':
        patch(client, here / f'{step}.diff')
    print(step)
    for label, file in [('Haskell', control / 'Reference.hs'),
                        ('procedural', control / 'Manifest.cod'),
                        ('configured', client / 'Manifest.cod')]:
        current = lines(file)
        print(label, change(previous[label], current) if label in previous else len(current))
        previous[label] = current
    if step == 'copy':
        for variant in ['mixed', 'static', 'lexical']:
            diff = here / f'{variant}.diff'
            patch(client, diff)
            print(variant, change(previous['configured'], lines(client / 'Manifest.cod')))
            patch(client, diff, reverse=True)
        for root in [control, client]:
            other = ['InlineFrame', 'FrameReference', 'Route', 'ManifestTokens']
            if root == client:
                other += ['Reject', 'Alternatives']
            report(root.name, [root / f'{name}.cod' for name in other])
            report(root.name, [root / 'Edits.cod', root / 'Observe.cod'])
        report('additional trials', [here / name for name in
               ['Map.cod', 'Payload.cod', 'Booleans.cod', 'Branches.cod', 'Grouping.hs',
                'Recursive.cod', 'Recursive.hs']])
