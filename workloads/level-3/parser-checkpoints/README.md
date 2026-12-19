# Retrying an operator declaration

An enclosing failure can abandon a complete declaration. In the [two-line input](replay.input), the first statement defines `+` and EOF then fails at byte 13. The [probe](replay.inc) runs those steps inside `attempt` before the normal file loop.

| Reader | First line on replay | Expression |
| --- | --- | --- |
| [06f5f0a](baseline.expected) | `reuse +@10..11 original +@10..11` | `(a + b) + c` |
| [Private pcl](replay.expected) | `define +@10..11 Lft 6` | `(a + b) + c` |

Both loops restart at offset zero with zero published statements. Only the second reader starts again with an empty table. The grammar in this example learns fixities line by line. CoD source itself uses module-level fixities.

This implements [Transactional parsing state](https://github.com/e-wrks/cod-lang/blob/2425551ceaaa1e0ec0f45a0e4187664d7054020b/spec/libraries/Parser.md#transactional-parsing-state) privately under the [decision in cod-effects #10](https://github.com/e-wrks/cod-effects/issues/10#issuecomment-7867180922). The [v0.5.1 rules for choice and sequencing](https://github.com/e-wrks/cod-lang/blob/v0.5.1/spec/libraries/Monad.md#choice-and-sequencing-in-the-trial) still govern consumption. There is no new cut or retry rule.

## One prefix in each run

[The grammar](reader.diff) keeps the fixed-capacity rows and spelling bytes in the result owner. The count moves from `File` to `run.state.visible`. The table supplied to each statement uses that prefix. A new definition initializes all four fields of the next row before advancing visibility. This deliberately happens **before** checking for junk at the end of a declaration. Only a complete statement increments `published`, including expressions and repeated declarations. Diagnostic registration is separate.

[Private pcl](pcl.diff) adds one UInt64 to ParseState, initialized by `fresh_run`. Each checkpoint keeps one additional local count. A successful child leaves its current prefix available to its parent. The enclosing count is still on the stack. Earlier visible rows must remain intact and no retained result may depend on a discarded row. The next branch can overwrite that slot. There is no general rollback of mutations, allocation, I/O or ownership.

| Path | What is restored |
| --- | --- |
| `attempt`, `look_ahead` | Attempt restores on either rejection. Lookahead always hides grammar edits, including on a committed failure whose cursor stays advanced. |
| `ordered_choice`, `choice_of_three` | The shared choice routine starts a retry with the original prefix, even at the same byte. A consumed miss still stops. Neither failed arm can supply grammar state when choosing a farther error. |
| `optional` | A match keeps edits. Both absence and committed failure restore the prefix. |
| `with_recovery`, `with_line_recovery` | The callback sees the original failure, its recovery cursor and the pre-construct prefix. A successful repair keeps its own edits. A failed repair restores the pre-construct prefix and the original failure. The line wrapper delegates to this path and registers the recovered diagnosis. |
| `repeat_to_end`, `repeat_until` | Save per item. Keep accepted items, discard a rejected or nonadvancing/out-of-range item's edits. The closer competes through the shared choice routine. |

Cursor movement and `finish_error` alone cannot reconstruct a checkpoint. The same applies to [restore_choice_entry](../../../booter/library/pcl/Session.cod), a cursor and hint reset with only a byte argument. No library combinator calls it. Token and expression steps advance directly. Sequencing and labels propagate outcomes, and `observing` returns a snapshot in the residual state. Checked departures propagate through the existing handlers. This comparison assigns no new recovery meaning to an exception.

The [manifest boundary](../parser-authoring/pcl/Boundary.cod) uses the library combinators for choice, rewind and line parsing. Historical clients with their own restoration include the [manual exchange](../declarative/Alternatives.cod), the [stored rule fallback](../stored-expression-rule/ExpressionRule.cod) and explicit cursor resets in [IndexedManifest](../transfer-manifest/IndexedManifest.cod), [State](../composition/State.cod) and [Ticket](../composition/Ticket.cod). They do not maintain the operator vocabulary. Those protocols would need to retain the prefix too before admitting grammar edits. The older [choice trial](../declarative/trials/choice.diff) is outside the active path.

## Replay

Use the [root build](../../../README.md) with its checked booter and file providers, GNU patch, Bash, Python 3 and GHC with Megaparsec 9.8.3. The host run used GHC 9.10.3. Run from the repository root with the pinned cod-effects history available.

```bash
set -euo pipefail
level=workloads/level-3
trial=$(mktemp -d /ws/EvtWorks/cod-stages/parser-checkpoints.XXXXXXXX)
git -C ../cod-effects archive eaa1ac6403e6e6000013d7d247849b2d96c3e4e0 \
    papers/examples/grammar-authoring | tar -xC "$trial"
TMPDIR="$trial" bash "$level/parser-checkpoints/check.sh" "$trial/papers/examples/grammar-authoring"
```

[The script](check.sh) takes copies of [Reader.cod](../operator-declarations/Reader.cod) and the bundled library. It builds the original and modified reader under the same source path, checking declarations, generating providers and linking the emitted objects to the normal file services. The test fragments run before the normal loop only in the probe builds. The two independent changes are also applicable by hand in disposable copies with `patch -p1 --fuzz=0` in the pcl and reader directories respectively.

* [Nested](nested.inc) accepts `+`, previews `**`, then uses the successful inner declaration in an expression. The outer attempt fails at EOF. The sibling sees the old prefix and recognizes a new definition. The regular loop produces the [two trees](nested.expected) with different associativity.
* [Repetition](repeat.inc) gives both strict loops the same two statements. Both report consumed failure at 27 with one visible operator and one publication. The enclosing attempt restores the empty prefix, then line recovery reports the [one error](repeat.expected). During development an uncorrected `repeat_to_end` left two operators visible.
* [Damaged input](damaged.input) gives the [same eight observations](damaged.expected) in the unmodified, checkpointed and inheritance readers and the pinned Megaparsec grammar. Junk at 27 discards `**`. Its use at 34 fails and `+` remains available. A later valid definition at 55 governs the next tree. The bad argument at 75 and final `ok()` both survive.
* The earlier [comparison](../operator-declarations) checks 34 statements per grammar including a second file in the same process. The [inherit edit](../operator-declarations/inherit.diff) changes only one context line in its patch to match the relocated count. The [tie](../operator-declarations/ties.input) and [recovery](../reader-adapters/recovery.input) cases also run.
* [Layers.cod](Layers.cod) checks same-byte changes, a farther diagnostic, committed failure without a second visit, failed lookahead, optional outcomes, recovery edits inside and outside an attempt, empty misses and progress violations in both loops. Two live sessions end with independent prefixes 6 and 1. Older tests cover hints, observation, diagnostic history, the checked departing closer and cleanup.

For the manifest and guarded action controls, reuse an unchanged [private driver](../private-profile) or prepare it once in the private build lane. Its library is copied. The script verifies the three base files against the driver's declaration spelling before staging the same change.

```bash
mkdir "$trial/driver"
bash "$level/private-profile/prepare.sh" "$trial/driver"
bash "$level/private-profile/build.sh" "$trial/driver"
bash "$level/parser-checkpoints/check-private.sh" "$trial/driver"
```

[This replay](check-private.sh) includes the guarded empty miss followed by successful false, successful zero, committed rejection, checked cleanup and cancellation, and the [eight manifest grammars](../parser-authoring). It runs the existing 864 projected rows and 324 forwarding rows with both run widths and checks the installed hashes. Remove the private trial directory once its consumers finish. Neither path changes the compiler, installed files or public library.

## Cost on the review host

The three library files grow by 21 nonblank lines and 1,048 bytes. The reader grows by one comment line and 62 bytes overall. There are no grammar-side branch snapshots or new parser adapters. Direct state construction needs one initializer. At 06f5f0a there were 12 hand-built instances across 11 workload files beyond `fresh_run`. The replay supplies it to the three older controls that construct their session directly.

For the uninstrumented grammar the native object’s `.text` grew from 786,656 to 792,272 bytes. The [storage observer](../declarative/observe_storage.c) uses the operator reader's two acquisition labels N and P. Requested bytes are totals for one file. No additional reservation was needed.

| Input | Owner | Reservations | Original bytes | Private bytes |
| --- | --- | ---: | ---: | ---: |
| Two lines | Result N, 32 bits | 15 | 567 | 559 |
| Two lines | Scratch P, 64 bits | 24 | 828 | 836 |
| Damaged | Result N, 32 bits | 49 | 1,694 | 1,686 |
| Damaged | Scratch P, 64 bits | 117 | 3,932 | 3,940 |

The count moves between owners for this reader. Other users of `fresh_run` pay the additional word per session. The existing checkpoints still use lexical storage, with no table copies. No throughput claim is made.
