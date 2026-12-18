# Two misses in one cache

Two left misses returned **41 and 41 on different targets in the same owner**. The alias still selected the first target after backing movement. Two left hits selected the same target and read 53 and 53 after the cache write. A hit followed by a miss read 53 and 41. No miss updated the cache.

This is private evidence from [d62c263](../view-bind/README.md) for [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7829305894). The ordinary loans follow v0.4.0 [Storage, binding access and placement](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#binding-access-and-placement) and [Regions, graph edges and backing movement](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Regions.md#graph-edges-and-backing-movement). The [cache example](https://github.com/e-wrks/cod-lang/blob/f5f219a0500ff3e866d8207cf12cb16981255844/design/ParameterUnification.md#when-a-cache-miss-creates-the-loan-target) and [bounded results](https://github.com/e-wrks/cod-lang/blob/f5f219a0500ff3e866d8207cf12cb16981255844/spec/ResultsAndCleanup.md#bounded-existential-owners) are from draft #81 at f5f219a.

## What ran

| Boundary | Result |
|---|---|
| [Ordinary leaf](Leaf.inc) returning a loan in O | Both private booters run the written hit and fresh allocation. A deferred write to a miss gives 43. |
| [Written lookup](Lookup.inc) with a bounded result | Both booters stop at the result bracket, 26:8 with [Support](Support.inc) and Leaf. |
| [Separate CoD checker](checker/body.cod) | Checks the two possible returns and the [consumer](Client.inc) against the declared bound, then emits a closed ordinary implementation. |
| [Native adaptation](Delivery.inc) | One call to lookup returns a lexical view. Each call runs the selected leaf, then gives pack the actual loan returned by that call. |
| [Alias of a formal](Formal.inc) | Before and after one observed move, the original compiler reports 1 then 0 for target identity. The private correction reports 1 then 1, also through a second alias. |

The checker uses the booter lexer and the earlier [single-loan scanner support](../singleton-choice/checker/__main__.cod). The seed translates this checker separately. [runner.py](runner.py) adds the ordinary declarations and test calls. The booter checks the verbatim leaf implementation and the emitted code. No action dispatch, installed owner, runtime change or public syntax support is involved.

### What carries the result

A side flag selects one of two readonly loans, one in X and one in Y. On a left selection the first slot carries the returned loan and the second borrows the right cache. On a right selection the second carries the result and the first borrows the left cache. Only the selected slot reaches the consumer. A later call has its own destination. This closes a gap in the earlier [fixed-target strategy](../paired-results/README.md#measured-costs-and-first-limits), since there is no pre-existing miss target to recover from a branch.

The extra slot is possible because this caller already has both caches. The five-word lexical view uses a discriminator and two locator/controller pairs. A discriminator and one locator resolved against live inputs could save space. It would need transport for the selected loan through return and use, including access, controller lifetime and failed delivery. This experiment leaves that representation open.

The checker verifies the written leaf header, recognizes the direct allocation under O and leaves the body to the booter. It checks each lookup arm's membership. At reception the declared bound controls equality. Two identical left calls still cannot reuse N1. Even replacing both lookup returns by the left arm fails to prove equality under the original promise. A singleton promise or a single actual store proves equality. A repeated name without proof gets a diagnostic at 21:31 and a note at 19:31. The independent later return at 32:33 remains visible. Tests also reject an out-of-bound arm, a missing guard, a wrong name, writes through a or b or the alias, and allocation under const owner O. Admission failures emit no body and no provider.

Each first projection binds a local a and then the actual alias `const ref again = a` before the second lookup. The two receiver positions generate four consumer paths. Owner tests compare the actual owners through sameOwner. Target tests compare the resolved loans through sameTarget. Paths with a common concrete owner call sameAtom. When two separate regions were created, opposite selections have provably distinct owners. Their guarded right operand is unreachable and lowers to false. This relies on the two explicit store constructions. The native compiler still rejects guarded sameAtom on two independent generic roles at 26:22. The separate checker makes no claim about arbitrary aliasing of unknown parameters.

### What changed in the private booter

[compiler.patch](compiler.patch) corrects two different failures.

* After `const ref a = first.a`, a second binding from a previously stopped at 50:9. Binding again from the same immutable projection instead ran. The trial reads the original checked projection from the fixed binding and reuses the local loan checks for owner, type, access, presence and reservation. A different owner and stronger access still reject.
* A bare alias of the Tree formal already passed checking. Its object plan inspected the name use for a field projection and missed the record layout on the formal. The correction uses the recorded formal's extent for each alias, keeping a locator across movement. After a write through a separate writable anchor and a move, the alias reads 43 and identifies the original target. Removing the writable anchor rejects allocation. The original comparison observes only identity after the move.

The native negative controls retain the first stop and leave rejected provider directories empty. Recovery to the later diagnostic for this bounded profile belongs to the separate checker. In particular, the native readonly write alone can stop before that later return.

## Verification and cost

[The model](model.py) and the executable matrix agree on 32 ordered pairs. There were 24 equal owners, 32 preserved aliases, four equal targets and ten guarded atom equalities. Role comparison, fixed miss targets, ownerless offsets, cache rereads and scalar snapshots disagree in 8, 4, 4, 24 and 24 pairs respectively. The counted variant logs each entry and allocation separately. The reversed-arm, renamed, reordered-bound, repeated-owner and deferred-write variants have independent expected observations.

[Failure.inc](Failure.inc) substitutes an ordinary publication observer around the same concrete lookup. The first call hits. The second allocates a leaf and attempts a deferred indexed read. On success, marker 88 appears and the pending value becomes 141. On cleanup failure, marker 99 appears instead, the first loan sees 53 and the pending value stays 41. Both runs reserve three trees. Withholding publication does not undo allocation.

| Native client | Complete source lines | Object .text bytes | Regional reservations |
|---|---:|---:|---:|
| Fixed O, three pairs | 42 | 8,711 | 9 |
| Split, 16 pairs | 115 | 25,551 | 48 |
| Shared, 16 pairs | 114 | 25,567 | 48 |
| Split with growth | 119 | 28,511 | 80 |
| Shared with growth | 116 | 27,295 | 64 |

For each 16-pair matrix, the two caches per pair and the 16 misses request 768 bytes total before stress growth. The view requires no regional allocation. Each large growth adds 1,048,592 requested bytes. [The linked movement observer](../fixity-expressions/observe_move.c) confirms 32 moves in the split run and 16 in the shared run at **each** of 32 and 64 regional pointer bits. The formal alias checks add ten moves. [Reservation counts](../action-invocation-and-dispatch/reserve.c) are independent of the finite model. The separate checker has 185,217 bytes of .text. The private booter grows from 129,900,741 to 129,912,533 bytes. Sizes are from GNU size -A on Linux x86-64.

## Replay

Use the primary checkout, pinned SDK, 1259b0c bootstrap objects and runtime, Python 3.11 or later and a free private build lane. Run from the repository root.

```sh
set -eu
h=workloads/level-3/hidden-loan
w=$(mktemp -d /ws/EvtWorks/cod-stages/hidden-loan.XXXXXXXX)
bash "$h/prepare.sh" "$w"
python3 -B "$h/verify.py" "$w"
python3 -B "$h/previous.py" "$w"
cat "$h/Leaf.inc" "$h/Lookup.inc" "$h/Client.inc" > "$w/read"
python3 -B "$h/runner.py" "$w" "$w/read" --lower
python3 -B "$h/runner.py" "$w" "$w/read" --run
```

[prepare.sh](prepare.sh) builds the d62c263 private baseline, the corrected booter and the checker, comparing the generated C providers of both booters with the existing bootstrap. No installation or successor build. [verify.py](verify.py) matched 252 commands including expected stops and 24 separately linked observations. [previous.py](previous.py) matched 705 previous view-bind commands with the new booter. The example prints owner equality, alias identity, result identity, guarded equality and both atoms, one number per line.

This is a fixed declaration and client slice. The checker accepts the illustrated names, two roles, one bounded result, two receptions, an alias, the written guard and observations, optional growth and an independent typed return. It accepts 8 KiB and 1,024 token slots including end of input. Branch duplication and a spare live cache loan are costs of this adaptation. It does not supply general native existential transport, open-ended control-flow refinement or a new inference rule.
