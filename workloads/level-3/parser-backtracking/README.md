# Backtracking at choice

Run the regular compiler against the bundled [pcl](../../../booter/library/pcl) under [v0.5.2 Parser](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/libraries/Parser.md#backtracking-at-choice). The runner accepts a build directory and an optional path to its checked successor.

```sh
bash workloads/level-3/parser-backtracking/check.sh build
bash workloads/level-3/parser-backtracking/check.sh build build/checked/bin/cod-booter
```

The [operator reader](../operator-declarations/Reader.cod) learns a definition, rejects at EOF and reads the same input again. Compare [replay](replay.expected), [nested success](nested.expected), [both repetition loops](repeat.inc) and [line recovery](damaged.expected). The grammar owns its table and publishes only the prefix selected by the [nominal mark](../../../booter/library/pcl/Session.cod). The library checkpoints the mark, cursor, publication count, diagnostic history and hints. Restoring a cursor alone leaves the prefix intact.

[Layers](Layers.cod) distinguishes retry at 0, recovery at 10 and a diagnostic at 11. It prints 6 and 1. The runner also rejects an offset or a publication count in place of the mark, including in the provider command.

[Entry](Entry.cod) checks both groupings. On input `z`, missing x at 1 and w at 0 before a pure success leaves w and y at 0 when y fails. Exhaustion keeps x at 1. Consuming success leaves only y at 1. The nested recovery cases use the underlying session counter directly. An inner cut is local to its recovery item. A later choice can retry, even when an enclosing choice is already committed. The high-level grammar’s `cut()` needs its separate parser context.

[The library](../../../booter/library/pcl/Choice.cod) retains links to immutable expectations and registered diagnostics. The working issue is copied on a failed first arm. The second arm receives the incoming checkpoint and a fresh outcome. On failure, the cursor for an enclosing retry stays separate from the selected diagnostic and its recovery position. Neither reader requires a library patch or another language toolchain for this check.

The [earlier staged comparison](https://github.com/e-wrks/cod-seed/tree/e8b6ea5e9aed3bbfbc7e7255019373c09736593d/workloads/level-3/parser-backtracking) keeps the pre-switch scripts, cost observations and comparator pins. The [tolerant list check](../operator-declarations/missing) also uses this regular library.

## Calling the current session

[Literal](Literal.cod) calls [optional_token](../../../booter/library/pcl/Parsing.cod#L149-L159) within `during`. The [v0.6.0 literal rule](https://github.com/e-wrks/cod-lang/blob/v0.6.0/spec/libraries/Parser.md#rune-predicates-and-lexemes) matches an exact spelling without skipping space. Empty spelling succeeds. A partial match or absence at EOF returns false without advancing. The byte positions on `a 界` are 0, 1, 5, 5.

[Optional](Optional.cod) checks empty success and retained consumption. After two misses and a required `y`, the expectations are `w`, `x`, `y` at zero. Matching `a` drops the earlier `w`. A cut keeps the later `x`, `y` error at one and prevents fallback. A pending rejection of `z` also survives an optional empty spelling.

[Commit](Commit.cod) calls the two child procedures of the regular
[Parsing module](../../../booter/library/pcl/Parsing.cod) directly. A cut in
the first step still permits a later choice to retry. The successful second
step delivers false. On rejection after a cut, the caller keeps 41. Remove
the cut and the permissive fallback succeeds. The command tests these paths
in one program and checks that the enclosing count of five returns.

[Steps](Steps.cod) repeats the two groupings from Entry. The empty success
retains w and y at byte zero. Exhaustion retains x at one. Consuming success
keeps y at one. [Unwind](Unwind.cod) fails during producer cleanup and
observes 41 before the checked exit reaches the handler. The continuation
and alternative stay idle. The caller's cut count returns to seven.

The driver also checks the previous Free and Nested inputs with selected
library names and both literal spellings. These calls exercise the session
and [commitment rule](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/libraries/Parser.md#committing-to-a-production).
The operator implementations need separate evidence.

[Delivery](Delivery.cod) uses a single-brace supplier to return directly
to the receiving procedure. After an empty false result the next miss
expects x and y at zero. After consuming z it expects only y at one.
The receiver marks a pending result after the child delivers. This lets
choice and sequencing finish their hint and consumption work on the way
out. [ReturnFailure](ReturnFailure.cod) checks both cleanup outcomes.
The thrown 52 skips delivery and preserves 41. Successful cleanup
publishes zero. These direct controls exercise the child modules without
selecting a generic operator.
