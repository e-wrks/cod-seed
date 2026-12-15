"""Nonblank source including imports and comments, on the actual paired edits."""
from pathlib import Path
from difflib import SequenceMatcher
import sys

stage = Path(sys.argv[1])
root = stage / "workloads/level-3"


def lines(path):
    return [line for line in path.read_text().splitlines() if line.strip()]


def change(left, right):
    added = removed = 0
    for tag, a, b, c, d in SequenceMatcher(None, left, right, autojunk=False).get_opcodes():
        if tag != "equal":
            added += d - c
            removed += b - a
    return f"{len(right)} (+{added}/-{removed})"


for label in ["Haskell", "procedural", "configured", "mixed", "static"]:
    prefix = "" if label in ("Haskell", "procedural") else label + "-"
    suffix = ".hs" if label == "Haskell" else ".cod"
    start, copy, reorder = [lines(stage / (prefix + name + suffix))
                            for name in ("limits", "copy", "reorder")]
    print(label, len(start), change(start, copy), change(copy, reorder))

for variant in ("control", "configured"):
    modules = ["InlineFrame", "FrameReference", "Route", "ManifestTokens"]
    if variant == "configured":
        modules.extend(["Reject", "Alternatives"])
    for group in (modules, ["Edits", "Observe"]):
        print(variant, *(f"{m}={len(lines(root / variant / (m + '.cod')))}" for m in group))


def sections(path, starts):
    source = lines(path)
    boundaries = [next(i for i, line in enumerate(source) if line.startswith(marker))
                  for marker in starts.values()] + [len(source)]
    assert boundaries[0] == 0 and boundaries == sorted(boundaries)
    print(path.name, *(f"{label}={end - begin}"
                       for label, begin, end in zip(starts, boundaries, boundaries[1:])))


# Disjoint sections of the actual five-arm sources, including spelling of
# owner roles, signatures and publication. Haskell also embeds its driver.
sections(stage / "copy.hs", {
    "setup": "{- cabal", "tokens": "spanned ::", "rules": "note ::",
    "end": "lineEnd ::", "choice": "declaration ::", "recovery": "recoverDeclaration ::",
    "report_and_driver": "-- Drain",
})
sections(root / "configured/InlineFrame.cod", {
    "setup": "using ", "terminals": "proc named(", "rules": "proc note(",
    "runner": "proc entered(",
})
for label in ("configured", "mixed", "static"):
    sections(stage / f"{label}-copy.cod", {
        "setup": "using ", "end": "proc line_end(", "view": "view Reader",
        "entry": "proc branch(", "terminals": "# Terminal", "rules": "proc read_alias(",
        "adapters": "proc syntax(", "leaves": "data Note " if label == "configured" else "type Rule;",
        "plan": "export data Plan", "choice": "proc choose(", "factory": "export proc prepare(",
        "run_and_publish": "export proc parse_declaration(",
    })
