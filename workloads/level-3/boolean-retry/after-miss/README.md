# A pure child after an empty miss

**A successful parser can return false without touching the session.** In [Common.cod](../Common.cod), change only the second choice from `x <|> y` to `x <|> parsed`, then print the outcome and offset. On input y the first token misses. The saved parser starts with the same pure false that already worked on a fresh session.

| Library | Output | What happened |
| --- | --- | --- |
| [15c7a1d](https://github.com/e-wrks/cod-seed/tree/15c7a1d9aa56c7bc814dffb3226cdfa423915c3d/workloads/level-3/boolean-retry) | `9 20 1 0 40 30 1 3 0` | The earlier failure reached both pure calls. The parser invoked fallback 30 and left EmptyFailure. |
| Corrected | `9 20 1 0 40 0 2 0` | Parser false succeeded at offset 0. The ordinary retry still entered 20. |

This private correction follows [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7827963800) and draft #72 at 7c1c6f2, [which supervisor gets the call](https://github.com/e-wrks/cod-lang/blob/7c1c6f288c5ad64c26a0ffe906718c46bfb20c0d/design/ActionReceiverConstraints.md#which-supervisor-gets-the-call) and [choice and sequencing](https://github.com/e-wrks/cod-lang/blob/7c1c6f288c5ad64c26a0ffe906718c46bfb20c0d/spec/libraries/Monad.md#choice-and-sequencing-in-the-trial). The original [v0.4.0 Boolean operations](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Monad.md#operation-families), public libraries and historical trials remain unchanged.

## Why the boundary matters

[choose](../../../../booter/library/pcl/Choice.cod#L220-L259) snapshots the left failure and restores the cursor, publication, registration and hints before entering the right supplier. The outcome still describes the previous call. A token reader writes a new outcome. A pure receiver can leave the old one intact. Inspecting its Boolean would conflate a delivered false with a miss.

[entry.patch](entry.patch) calls [succeed](../../../../booter/library/pcl/Choice.cod#L53-L55) immediately before **each entered child** in the two private implementations of `combine`. It writes only EmptySuccess. This is after the checkpoint and, on retry, after restoration. The child can overwrite it. Initializing the left child also covers a choice entered on a session with an earlier failure. A committed failure or a success skips the right supplier entirely. A checked departure bypasses normal outcome handling.

* The scalar [Pick](../../action-syntax-and-pcl/pcl/Alternative.cod) can deliver a Boolean even on a reported failure. Session state controls the retry. `Reject` returns false with EmptyFailure because both x attempts really missed. `Direct` returns the same bit with EmptySuccess after the pure second child.
* In the [guarded boundary](../../shared-bind/Boundary.inc) initialization precedes the local guard. A rejecting leaf records its outcome and diagnostic before invoking `@reject`. It cannot complete its delivery. The existing guard returns control to ordered choice. Neither propagation nor sequencing changed. This comparison assumes that rejection protocol.
* Both groupings of x, pure false and y now skip 50. A following z fails with x and z at 0. Previously y consumed and only z remained at 1. Pure true agrees on the stopping point. After consuming y, a fresh independent choice reports EmptySuccess at 1. Wrapping that same choice in `continue_with` retains ConsumedSuccess at 1. The next miss reports x and z at 1 in both cases. This uses an ordinary five-line helper to call the action inside the continuation. Directly nesting that supplier inside `during` stopped at the outer call with an unproved scalar supply on both paths.
* In [Reader.cod](../../shared-bind/Reader.cod), only want_b changes to an effect-free receiver for the first r input. The old `9 10 60 0 1 1 99` becomes `9 10 40 51 0 0 1 0 99`. Both stages of the imported helper execute. The true control supplies 7. Two real misses still enter 60. On ab, consumption of a still commits the r miss at 1 with pending output 88. Throwing in the middle step after the pure success gives 40, cleanup 45 and handler 107, retaining 88 and skipping both the final stage and fallback.

## Replay

Use the [original prerequisites](../README.md#replay) and a fresh private lane, starting in the repository root. Run the following in order. The stage script constructs both client vocabularies, checks that the paired executables and source trees initially agree and applies the patch only to the test trees. The older `bind.py` assembles its own historical clients, so use the prepared-tree driver below for this replay.

```sh
set -eu
h=workloads/level-3/boolean-retry
w=$(mktemp -d /ws/EvtWorks/cod-stages/boolean-retry.XXXXXXXX)
bash "$h/prepare.sh" "$w"
bash "$h/after-miss/stage.sh" "$w"
python3 -B "$h/after-miss/check.py" "$w"
python3 -B "$h/verify.py" "$w" ../cod-effects
python3 -B "$h/../shared-bind/regression.py" "$w"
python3 -B "$h/after-miss/bind_checks.py" "$w"
```

[examples.py](examples.py) creates ordinary CoD callers. [check.py](check.py) checks declarations, providers and native runs with exact traces before and after, leaving sources, logs and provider outputs in `$w/after-miss`. The original Boolean suite repeats all 64 pairs, the two presentation orders, the four earlier calls, 31 shipment observations and negative cases. The choice and shared-bind regressions separately exercise checked exits, attempts, commitment, hints, nested choice, reentry, recovery, cleanup and pending transfers.

## Verification and cost

The correction suite matched 120 commands across the two private trees. Each tree ran 11 scalar and eight guarded callers in three modes. The separate inline continuation control stops at 87:1 in all three modes on each tree, with no provider. The 204 original Boolean checks, 117 earlier choice checks and 162 bind checks also matched, including their documented limits. All 50 installed hashes stayed unchanged.

The scalar boundary adds 57 source bytes and the guarded boundary 53, including the import. Each executed child gains one call to `succeed`. An idle alternative incurs no call. The patch introduces no new checkpoint, receiver, allocation or stored field. It leaves the session out of the pure call method. There are no application edits to implement the correction. On the default Linux x86-64 build, GNU `size -A` measured the following whole client objects with equal-length paths.

| Caller | Previous .text | Corrected .text | .rodata, both |
| --- | ---: | ---: | ---: |
| Saved | 574,415 | 575,535 | 1,344 |
| Read | 602,283 | 603,467 | 1,408 |

The two private vocabularies still use separate library roots. This changes neither the compiler nor the public library. The earlier capability, general bind and installation limits remain.
