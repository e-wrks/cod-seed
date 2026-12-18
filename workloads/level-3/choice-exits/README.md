# Which rejection survives the next choice?

On the single byte `z`, two parsers miss on `x` and `w`. A third succeeds with zero. When the caller then requires `y`, the diagnostic at offset 0 depends on **where the empty label was applied**. The same three visits give three different expected sets.

This private [#77 comparison](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7825854115) starts from [4dfe42f](../bind-lifetime/README.md). It tests draft #72 at b8f2d3d, [choice and rejection](https://github.com/e-wrks/cod-lang/blob/b8f2d3d34b70533f3815e765cbf003c3f973fe4b/design/ActionReceiverConstraints.md#which-rejection-survives-the-next-choice) and [Alternative](https://github.com/e-wrks/cod-lang/blob/b8f2d3d34b70533f3815e765cbf003c3f973fe4b/spec/libraries/Monad.md#proposed-capabilities-for-composition). The sources retain the private `Parsing` type and [#82 declaration spelling](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/Source.md#generic-clause-introducers). General caps, Boolean migration, shared bind and public adoption remain separate.

## Replay

Use the primary Linux x86-64 checkout with the pinned SDK and 1259b0c runtime and provider objects. Reserve one private build lane. From the checkout root run

```sh
set -eu
h=workloads/level-3/choice-exits
work=$(mktemp -d /ws/EvtWorks/cod-stages/choice-exits.XXXXXXXX)
bash "$h/prepare.sh" "$work"
python3 -B "$h/verify.py" "$work"
size "$work"/{base,trial}/build/bin/cod-booter
```

[prepare.sh](prepare.sh) reconstructs the private bind-lifetime profile and applies [compiler.patch](compiler.patch) only to the second copy. One private seed builds both booters. Both check their provider sources against the primary build. No installation, successor build or change to the shared runtime or libraries. [verify.py](verify.py) runs isolated clients with four workers by default. Use `JOBS=1` for serial replay. [cases.py](cases.py) assembles the source edits. Full inputs, command logs, generated providers and measured objects remain under `$work/cases` until the reviewer retires the scratch directory.

All **147 commands** matched the predictions. The base has five accepted clients, four rejections and one split result. The trial has 24 accepted clients, 14 rejections and the same split. Each client runs through declaration checking, provider generation and hosting. Every rejected provider leaves its output directory empty. Captured is the split case described below.

## One site, two possible departures

[Mixed.cod](Mixed.cod) constructs the two groupings before installing the session. The actual imported [monad operator and pcl implementation](../action-syntax-and-pcl/pcl/Alternative.cod) store two selected actions per pair. [Boundary.cod](../action-syntax-and-pcl/pcl/Boundary.cod) enters pcl's ordered choice on each invocation. The same `selected()` at 82:18 sees both exceptions. There is no external specialization or model in this path.

* The original [TwoErrors](../action-invocation-and-dispatch/limits/TwoErrors.cod) gives 41 for each self-pair on both builds. Both mixed orders stop at 16:23 on the base. Both give 41 on the trial. The separate Cold client prepares all four choices with no session and prints only 9. [Mini](../action-invocation-and-dispatch/invocation/Mini.cod) still gives 41 with its argument. Its unary self-pair fails at 19:18.
* Entry markers are 10, 20 and 30 plus cursor. Cleanup markers are 15, 25 and 35. Throwing Syntax gives 10,15 then 117. Throwing Build after the empty first rejection gives 10,15,20,25 then 243. Neither retries a throw. Reverse catch order, reverse union order, nested handlers, inferred pair and two helpers each handling one category and declaring the other all agree.
* Omitting either catch reports 82:18. Direct calls of the inferred left and right composites with either single handler report 112:11. Both checking modes also find the independent later throw, return 8 and mark incomplete coverage. Hosting stops at the first call. Narrowing the pair or the second choice to one category fails even before invocation. Omitting the live context fails separately.
* Reentry starts another pair in a fresh run inside the first reader, catches Build with payload 44, then unwinds another installation through a caught assertion. The old mode 9 and cursor 0 return. The outer choice completes with the original hints. Recovery snapshots the original issue, consumes `z` if available or succeeds empty at the end and checks the restored issue again. In Fault, failed cleanup of the last leaf leaves the caller's 41 intact at either cursor in both groupings.

The base closed a receiver into one exception and rejected a stored action with more than one exit. The trial interns the union of checked identities separately from incoming symbols. It passes the existing type-key storage to completion and retains one additional UInt64 index per name-work row. Each member goes through ordinary call completion at invocation. The existing handler router opens a guarded site on a second identity. Execution tests both identities because the last category and destination recorded at a site alone cannot identify the thrown value. No added action word, runtime table or handler dispatch. The patch changes seven private compiler files, 92 added lines and 103 removed, including moving the union helper.

## The next token

| First reader | Last reader | No label | Inner only | Whole right grouping |
| --- | --- | --- | --- | --- |
| Empty miss | Empty zero | x,w,y at 0 | x,y at 0 | y at 0 |
| Attempted miss at 1 | Empty zero | w,y at 0 | y at 0 | y at 0 |
| Either retry above | Consumes z | y at 1 | y at 1 | y at 1 |
| Committed miss at 1 | Either, idle | x at 1 | x at 1 | x at 1 |

The follow-up token runs through `continue_with`. On commitment it stays idle. Wrapping just the first reader with `attempt` admits the second at 0. The diagnostic for x at 1 cannot contribute a hint there. The tests compare expected items without requiring display order. Empty zero in the first arm stops immediately. [Flag.inc](Flag.inc) also stops on a successful false with visit 10, then enters 10,20 when the first parser rejects empty.

The main run prepares both trees once. Whole applies a label to the ready right grouping. For an inner label, [Field.cod](Field.cod) isolates a separate receiver-body limit. Storing the inner choice behind `delegate(self.child)` stops at 17:5 with code 186. Direct `self.child()` permits that construction. Putting a checked invocation directly inside the label supplier with handlers outside stops at 84:35 with completion code 3 in Inline.

[Label.inc](Label.inc) instead handles the exits in `apply` and wraps that call. Its first six lines cover the whole label. The nine additional lines make a concrete receiver that constructs the inner pair in a fresh arena when reached. Both levels still use the imported operator. Adapted, Inner and AdaptedWhole keep this same receiver and vary only which call uses the label. The 18 comparisons use nonthrowing schedules. Handler behavior across both choices is tested separately on the ready trees. The extra arena and repeated pair construction are costs of the inner adapter.

## Pending return

[Pending.inc](Pending.inc) isolates [pending return inspection](https://github.com/e-wrks/cod-lang/blob/b8f2d3d34b70533f3815e765cbf003c3f973fe4b/spec/ResultsAndCleanup.md#inspecting-a-pending-return) and [tail transfer](https://github.com/e-wrks/cod-lang/blob/b8f2d3d34b70533f3815e765cbf003c3f973fe4b/spec/ResultsAndCleanup.md#explicit-tail-transfer). This concrete wrapper uses a synchronous rejection symbol, a fresh checkpoint, one diagnostic snapshot and a right success with no prior hints. It does not implement general choice. The caller supplies a live session and receives the result only after cleanup.

| Path | Order after the empty left miss | Empty zero, then y | Consuming zero, then y |
| --- | --- | --- | --- |
| Ordinary | Right 20, bare test 11, value test 12 | x,y at 0 | y at 1 |
| Transfer | Bare test 11, right 20 | y at 0 | y at 1 |

The pending value test merges the hint without binding the payload. Transferring retires that work before the right result exists. A later failed cleanup leaves 41 on both paths. The ordinary right already ran and may have moved the cursor. The cancelled transfer never enters it. A surviving boundary must do the merge if the implementation transfers.

Passing the run and saved failure explicitly to `retry` makes all three commands agree. Captured inlines this helper and reads the installed view and saved local from cleanup. Both booters run it with the same output but stop at 81:13 with completion code 3 in declarations and provider generation. That discrepancy remains open.

## Independent predictions and costs

[model.py](model.py) compares nested choice with a left-to-right scan for this finite domain. Each of three leaves offers an empty rejection, committed rejection, empty zero, consuming zero or throw. Both groupings agree in all 250 traces. Dropping hints changes 12, retrying throws or commitments changes 60 each and retrying zero changes 120. Ignoring the diagnostic offset changes two of the 18 label cases. [Matrix.inc](Matrix.inc) puts all 125 triples through both actual native groupings in one process. The verifier checks visits and cleanups, payload or thrown identity, cursor, outcome and the next issue where applicable. This domain gives no general reassociation rule. [Other grouped failures differ](../action-contracts/README.md#commitment-and-independent-controls).

On Linux x86-64 at the default width, GNU `size` reported 135,457,941 and 135,509,773 text bytes for the two private booters, a difference of 51,832. The client figures include their reachable modules and instrumentation. They measure whole objects and cannot isolate a per-call dispatch cost.

| Trial client | CoD lines | Object text bytes |
| --- | ---: | ---: |
| Self-pair or mixed construction | 19 | 604,203 |
| Mixed, declared pair | 118 | 652,533 |
| Mixed, inferred pair | 118 | 652,573 |
| Matrix | 127 | 656,421 |
| Whole, ready | 121 | 649,896 |
| Adapted, no label | 128 | 652,624 |
| Adapted, inner label | 128 | 652,592 |
| Adapted, whole label | 128 | 652,664 |
| Pending | 114 | 635,259 |
| Flag | 62 | 581,306 |

The shared private library already supplies the 25-line Alternative module and 18-line boundary module. The main application writes four choice expressions for the two trees. Each invocation visits one or two ordered-choice boundaries depending on grouping and which child stops. The concrete pending comparison adds a saved failure and a retry procedure taking the session and failure loans. All costs here belong to these callers. No general operation latency or storage bound was measured.
