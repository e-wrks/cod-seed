# Composing the manifest reader

The configured [manifest](Manifest.cod) builds a reusable Boolean action with
the public monad operator. [Add copy](copy.diff) for the five-rule example,
then [reorder](reorder.diff) the final alternatives. Both reference spellings
produce the same name and target spans. They have separate recognition rules.
The [drivers](drivers.diff) run the action after the factory returns, twice
with separate parsing and output regions. Only a terminated declaration
publishes its winning draft.

The Boolean controls retry. A successful false result stops, as does a
consumed failure. [Alternatives](Alternatives.cod) saves a checkpoint per
chain invocation. On retry it gives the existing ordered choice the saved
entry and the accumulated failure. No parser runs twice to reconstruct a
failure. This adapter implements the **left fold**. Use an independent
checkpoint for a nested choice. The separate right grouping in
[Branches](Branches.cod) uses the existing three-way helper.

On `frame dispatch ?` the five-rule expression and Megaparsec report only
`=` at byte 15. The procedural control also expects `[`. Both recover
the copy on the next line with span [17,42). [Grouping](Grouping.hs)
isolates the difference on two bytes.

Two other implementations apply over the copy edit. The [static](static.diff)
variant constructs a nested type literal and checks the complete order against
a closed realization. The [mixed](mixed.diff) variant checks two literal
positions alongside three configured receivers. **Both repeat the order in
executable code.** With [the frame before the copy](order.manifest), swapping
only two leaves fails type checking. Changing the signature to agree restores
the original result. The parser changes only when the executable actions also
swap. In Megaparsec the one grammar edit suffices.

## Reproduce

Use the normal Linux root build, GHC with megaparsec 9.8.3 and
parser-combinators 1.3.0, and the paired examples at
[cod-effects 3194180](https://github.com/e-wrks/cod-effects/tree/3194180/papers/examples).
From the cod-seed root, with a sibling cod-effects checkout, run

```sh
tmp=$(mktemp -d)
git -C ../cod-effects archive 3194180 papers/examples/dependent-rules papers/examples/grammar-authoring | tar -xC "$tmp"
examples=$tmp/papers/examples
d=workloads/level-3/declarative
bash "$d/check.sh" "$examples/dependent-rules" build/bin/cod-booter
bash "$d/check.sh" "$examples/dependent-rules" build/checked/bin/cod-booter
bash "$d/lists.sh" "$examples/grammar-authoring"
```

The scripts extract older controls from Git and translate their clauses in
private copies. The list control compares strict and mixed recursive policies
on the pinned public expression reader. The manifest script compares the
probe observations, changed files, trivia, diagnostic groupings and the
order edit. It checks [mapping and dependent length](Payload.cod), reentry,
Boolean action behavior and several reduced compiler limits separately.

Storage rows contain region, pointer bits, root extent, reservation calls,
requested bytes, used bytes at release and capacity. G holds grammar, N
holds output and P holds the session. The observer checks the acquisition
and release order of this driver. Whole object sizes and defined text symbol
counts include drivers and providers present in the emitted object.
These are comparison workloads for [cod-effects #10](https://github.com/e-wrks/cod-effects/issues/10).
