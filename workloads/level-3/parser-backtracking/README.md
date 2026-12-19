# Backtracking at choice

For the short [CoD grammar review](../../README.md#writing-a-grammar-with-pcl), run `bash workloads/pcl.sh`. The independent regressions below keep the [3b3d3a7 comparison](https://github.com/e-wrks/cod-seed/tree/3b3d3a78dd1661558f9177a6223914d532fe2d3d/workloads/level-3/parser-backtracking) available.

Use the [agreed Parser sections on choice and transactional state](https://github.com/e-wrks/cod-lang/blob/7011266e3cbc9674b0356df64ab3536370b86a63/spec/libraries/Parser.md#backtracking-at-choice) and the [reader acceptance](https://github.com/e-wrks/cod-effects/issues/10#issuecomment-7868323643). The [v0.5.1 trial](https://github.com/e-wrks/cod-lang/blob/v0.5.1/spec/libraries/Monad.md#choice-and-sequencing-in-the-trial) and [earlier checkpoint comparison](https://github.com/e-wrks/cod-seed/tree/7da160a5b6419cfb4b3288d5c620f2781052b30f/workloads/level-3/parser-checkpoints) remain independent controls.

## Run a caller privately

From the repository root with the checked build and SDK present, stage the regular checked driver with its own library. This copies the bundled library and applies [five file edits](pcl.diff). Only temporary paths are written. Use a fresh destination, since copying over an installed library link would change other consumers.

```bash
set -euo pipefail
ulimit -s 65536
level=$PWD/workloads/level-3
testdir=$(mktemp -d /ws/EvtWorks/cod-stages/pcl-choice.XXXXXXXX)
export TMPDIR=$testdir
bash "$level/parser-backtracking/stage.sh" "$testdir/checked"
tool=$testdir/checked/bin/cod-booter
"$tool" --run "$level/parser-backtracking/Layers.cod"
```

Expect 6 and 1. This route uses v0.5.2 declarations. For the generic operator and the five-rule grammar use the [private profile](../private-profile) instead. Its preparation uses the [earlier patch](https://github.com/e-wrks/cod-seed/blob/9656f0d/workloads/level-3/parser-backtracking/pcl.diff) on the frozen sources. The active compiler patch, LLVM, runtime and public installation are unchanged.

## Replay

Use a GHC package environment containing Megaparsec 9.8.3 and a sibling cod-effects checkout with the pinned paper sources. Keep the shared bootstrap lane free for the private build. A prepared private build with the same pcl sources may be reused. Run in the same shell as above.

```bash
git -C ../cod-effects archive 319418020ef40a4a63ca87b6d30e0d2ef81916c5 \
    papers/examples/grammar-authoring papers/examples/dependent-rules | tar -xC "$testdir"
examples=$testdir/papers/examples
bash "$level/parser-backtracking/check.sh" "$examples/grammar-authoring"
driver=$testdir/driver
mkdir "$driver"
bash "$level/private-profile/prepare.sh" "$driver"
bash "$level/private-profile/build.sh" "$driver"
bash "$level/private-profile/check.sh" "$driver"
bash "$level/parser-backtracking/clients.sh" "$driver"
bash "$level/parser-authoring/verify.sh" "$driver"
```

Additional application and control replays use the legacy stage internally. The original paper scripts and Haskell programs retain their own policies.

```bash
bash "$level/transfer-manifest/authoring/check.sh"
bash "$level/transfer-manifest/authoring/check.sh" "$examples/dependent-rules" --shared
bash "$level/composition/check.sh" "$examples"
bash "$level/declarative/check.sh" "$examples/dependent-rules"
bash "$level/declarative/lists.sh" "$examples/grammar-authoring"
for mode in --shared --labelled --whole; do
    bash "$level/operator-declarations/check.sh" "$examples/grammar-authoring" "$mode"
done
sha256sum --quiet -c "$driver/preserve"
```

[Check the counted-byte substitution](../transfer-manifest#counted-payload-cost) with the source driver archive when needed. Retire only the disposable test directory after all consumers finish.

## What choice saves

[The shared operation](pcl.diff) checkpoints each arm of ordered_choice. The three-way choice nests that operation. The incremental [Alternatives](../declarative/Alternatives.cod) fold keeps one first-arm flag and calls the same library step. The [imported operator](../private-profile/guarded/pcl/Alternative.cod) enters through the guard and ordered choice. Each arm starts fresh. A successful arm wins, including false, zero and empty results. A later failure outside the choice cannot restart it. Checked departures run cleanup and propagate.

Each arm snapshots the session’s UInt64 cut count. If it changes and the arm rejects, keep that failure and its recovery position, discard tentative grammar changes and publication, and skip all remaining arms. The step returns whether another arm may run. This distinguishes an empty failure after a cut from a retry even in the incremental fold. See [the returning cut and nested recovery](../parser-authoring/cut). Callers without cuts need no dynamic installation.

Ordinary failure restores the cursor, visible prefix, publication count, diagnostic history and incoming hints, even at the same byte and even for the last arm. Exhaustion reports EmptyFailure. The working diagnostic keeps the farthest position. Ties combine compatible expectations and give custom errors priority. Recovery uses the failed branch's synchronization position independently of the diagnostic offset. [Layers](Layers.cod) checks retry at 0, recovery at 10 and an error at 11. Explicit attempt can still reset the recovery cursor.

The session has an extra optional edge to expectations at entry. A deeper error can win the diagnostic while an earlier token remains relevant if an outer alternative later succeeds empty. [Mixed](../choice-exits/Mixed.cod) checks ten schedules in both groupings with actual visits and cleanup. After matching z and missing x at 1, missing w at 0 and succeeding empty, the next y reports w and y at 0. Exhaustion reports x at 1. Consuming success discards abandoned expectations. [IndexedManifest](../transfer-manifest/IndexedManifest.cod) checks the same distinction after failed recovery using the route hint and the saved frame error.

The session also holds a UInt64 recovery position and the exported `type GrammarMark =: UInt64`. The mark represents one grammar's visible table prefix. The [operator reader](../operator-declarations/Reader.cod) converts it to an index and converts the next count back. Direct assignments from offset or published reject in checking, provider generation and hosting, with no rejected provider. The mark carries no session identity. Input, other writes, output, allocation and the physical contents beyond the prefix remain outside rollback. No new cut operation is provided.

## Readers, related clients and costs

* [Operator replay](check.sh) compares the installed unlayered reader from 7da160a with the staged reader. The failed EOF probe changes reuse to define. The nested child sees the definition, a sibling sees the prior vocabulary, and a fresh run starts empty. [Damaged input](damaged.expected) retains +, diagnoses trailing junk at 27 and unknown ** at 34, accepts a later ** definition and reaches the missing term at 75 and later calls. The final list compares precedence with explicit grouping after recovery. Both strict repeaters retain one definition and one publication on the failure at 27. Their advance checks, the consumed malformed closer and optional's consumed failure stay separate. An isolated infixl in the adapter recovery input can now succeed as a name. A permissive sibling can accept malformed input.
* In that linked comparison object .text grew from 786,656 to 854,896 bytes. The nine-line damaged file took 157 scratch requests in both builds. Requested bytes grew from 5,179 to 5,211 and used bytes from 5,408 to 5,440. The result graph requested 2,398 bytes in 72 requests, down eight bytes. The row loan crosses parsing through a regional formal so it can survive backing growth.
* [Five-rule reader](../parser-authoring) shares its frame and note rules with the short review. Both frame orders pass [the same seven cases](../parser-authoring/frames.expected). A short payload at 60 precedes a valid empty frame at 61. The 756 grammar rows and 324 forwarding rows check two explicit changes to the reference projection. Both associations retain = and [ at 15. The rejected copycat keyword preserves byte 347 instead of the shallower alternatives at 343. Reverse uses the independently checked Haskell retry variant. On ab both choice trees now restore 0 and expect ! at 2. The Haskell controls still show the earlier consumption distinction. The copy grammar retains 17 reservations for 301 bytes. At two pointer widths its parser scratch grows from 198 requests for 4,224/5,624 bytes in the earlier comparison to 259 for 5,574/7,462 after explicit commitment at the two frame delimiters. The [uncut reader](https://github.com/e-wrks/cod-seed/tree/611017b8039414bce710cdf2067e5f3431ddc667/workloads/level-3/parser-authoring) used 343 for 7,306/9,866. Before retaining the extra entry hints the staged comparison took 289 for 6,198/8,194. These measurements cover the complete changes file, including new arm visits, snapshots and merges.
* [Manifest variants](../transfer-manifest/authoring) cover the counted, entry, reject, explicit and dynamic views, shared tokens and methods. The [CoD probe](../transfer-manifest/authoring/probe.expected) retains both former wrapper positions for comparison. The historical baseline and rejected syntax experiments use their pinned inputs. The fourth linked marker is now 526 for keyword continuations at 5 and 26. Reversing one expression also works in the configured, mixed and static [composition](../composition) clients.
* [Direct clients](clients.sh) include stored x/y rules and term probes, labelled failure, typed payloads, boolean retry, false and zero success, reentry and checked exits. Stored ((y)) now reaches y and returns 115. [Reader](../shared-bind/Reader.cod) tries the fallback after consuming a and missing r. The 19-expression recursive comparison gives the Haskell call arm an explicit try. The symbol, fresh-owner, borrowed-result and source-access fixtures that only use pcl data or primitives need no choice adaptation. The earlier action-syntax grammar copies share the updated rule bodies. Reconstruct older isolated compiler experiments at their own pins.
* Remaining explicit checkpoints cover standalone attempts, lookahead, observing, sequence and label probes, optional suffixes, diagnostics, recovery and cleanup. The independent Haskell controls, historical diff inputs and nonparser Boolean combinators keep their own semantics. Production, public integration and installation remain separate.
