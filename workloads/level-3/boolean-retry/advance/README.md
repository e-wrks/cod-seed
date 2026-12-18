# A fresh step inside a committed bind

On `ar`, the first step consumes a. The second consumes r and tries optional x. The last step returns a Boolean without touching the session. A required y then fails at offset 2. **The failure is committed and expects both x and y.** At [579ebbd](../after-miss/README.md) the same visits and offset hid the loss of x. An independent bind after a miss could also skip its middle reader altogether.

This is the guarded half of the [Boolean retry comparison](../README.md), using [#72 at 7c1c6f2](https://github.com/e-wrks/cod-lang/blob/7c1c6f288c5ad64c26a0ffe906718c46bfb20c0d/spec/libraries/Monad.md#choice-and-sequencing-in-the-trial), the [original shared-bind pins](../../shared-bind/README.md) and [supplementary #77 observations](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7828641104). The correction is private. The installed pair, compiler, public library, ordinary Boolean operations and both earlier choice entry fixes stay unchanged.

## Two points of entry

[advance.patch](advance.patch) calls [succeed](../../../../booter/library/pcl/Choice.cod#L53-L55) on the active session before the first guard and inside the continuation supplier before its guard. The first call starts an independent computation. The second starts a new step only when [continue_with](../../../../booter/library/pcl/Choice.cod#L77-L131) has accepted the first result, saved its consumption and set aside its eligible hints.

When a pure step inherits ConsumedSuccess, the hint merger treats it as having consumed input and drops the old hints. Starting that step with EmptySuccess lets the merger apply the hints before the sequence restores commitment. Initializing the outcome *before* calling continue_with instead erases the preceding consumption. This losing variant calls fallback 60 on ar. The guard still requires rejecting children to record their outcome and diagnostic before leaving through `@reject`. No decision examines the Boolean value.

[readers.py](readers.py) derives native callers from [Reader.cod](../../shared-bind/Reader.cod), the original suffix and the explicit wrapper. The imported `twice` and both operator implementations are unchanged.

| Probe | Earlier guarded path | Both entries initialized |
| --- | --- | --- |
| Completed x miss on r, then independent twice from pure false | `9 3 0 88 0 120 99` | `9 40 51 0 0 1 0 99` |
| ar, explicit success in testNumber | x and y at 2 | x and y at 2 |
| Delete only that success call | y at 2 | x and y at 2 |
| Return n != 0 directly | y at 2 | x and y at 2 |
| Pure middle step after a and optional x | y at 1 | x and y at 1 |

The independent call agrees with both a fresh session and a first receiver that explicitly succeeds. Only the first entry fixes this case. Only the continuation entry fixes the hint. The four middle-step callers vary consumption and a live hint independently. Only prior consumption together with a live hint changes the expected set. The other cases retain their empty or committed failure and offset. No earlier alternative supplies another hint in this matrix.

The native suffix uses a third bind. The wrapper requires y outside the two binds. Both compare ar and br, arx and brx (x consumes, only y at 3), ary and bry (success at 3, returning false and true), ab (committed r miss at 1) and r (two empty misses permit fallback). The wrapper also tries the whole arm. Its rewound failures reach fallback at offset 0. Successful arms stay successful. A failed arm leaves the caller's 88 untouched until a fallback succeeds.

## Exception observations

The same [Faults edit](../../shared-bind/faults.diff) reaches handler 107 after cleanup 45 on ar and ab, leaves 88 at cursor 1, and skips the final step and fallback. The initial throw on b reaches 203. The simple correction leaves the residual outcome at 2 instead of 0 on the two middle throws. These numbers describe a field after a checked departure. Neither indicates a delivered result.

[Restore.inc](Restore.inc) compares saving the previous outcome around the continuation guard and restoring it on exceptional exit. This reproduces the earlier Faults log and keeps the corrected successes, misses and hints. Applying the same restoration to the first guard as well lets the enclosing first guard overwrite the inner restoration as it unwinds. The observed status goes back to 2. The comparison keeps both alternatives separate and makes no general guarantee about state after an exception.

## Replay

Use the [original prerequisites](../README.md#replay), including the pinned cod-effects object and one free build lane. Run from the primary checkout, once per fresh directory.

```sh
set -eu
h=workloads/level-3/boolean-retry
w=$(mktemp -d /ws/EvtWorks/cod-stages/boolean-retry.XXXXXXXX)
bash "$h/prepare.sh" "$w"
bash "$h/after-miss/stage.sh" "$w"
python3 -B "$h/advance/profiles.py" "$w"
python3 -B "$h/advance/check.py" "$w"
python3 -B "$h/verify.py" "$w" ../cod-effects
python3 -B "$h/../shared-bind/regression.py" "$w"
python3 -B "$h/after-miss/check.py" "$w"
python3 -B "$h/advance/bind_checks.py" "$w"
```

[profiles.py](profiles.py) preserves the prior guarded sources and sets up independent library roots around one executable. Only the private test copy of Boundary.cod receives the two-entry correction. [check.py](check.py) checks declarations, provider generation and exact native traces. Inspect `$w/advance/<profile>/<caller>` for inputs, logs and selected objects. [bind_checks.py](bind_checks.py) replays the other shared-bind controls. Faults moves into the direct comparison so the two changed residual observations are visible and the old expectation remains reproducible.

## Measurements

Across all seven library variants the focused replay checked 53 caller and library combinations, 159 commands and 13 object measurements. The other suites covered 204 Boolean commands, 117 choice commands, 120 previous pure-child commands and 159 remaining shared-bind commands. This includes the earlier expected stops, original 64 policy pairs, all 96 bind schedules, checked failures, cleanup, reentry and recovery. All 50 installation hashes matched.

The table reports UTF-8 source deltas from the 1,437-byte guarded Boundary.cod and whole object .text bytes from GNU `size -A` at default width. The executable is shared. The Pure and Faults .rodata sections stayed at 1,440 and 1,408 bytes respectively.

| Profile | Boundary delta | Pure .text | Faults .text | Observation |
| --- | ---: | ---: | ---: | --- |
| prior | 0 | 615,035 | 650,399 | Both stale outcomes |
| first | +26 | 615,579 | 650,991 | Fresh invocation fixed |
| second | +22 | 615,611 | 651,087 | Hints fixed |
| premature | +52 | 616,075 | unmeasured | Spurious retry |
| both | +48 | 616,139 | 651,615 | Both fixes, residual 2 |
| restore | +314 | 618,571 | 654,335 | Both fixes, residual 0 |
| outer | +301 | 618,411 | 654,111 | Both guards restore, residual 2 |

The test tree uses **both**. It adds one outcome initialization per entered step, with no new receiver, allocation, stored field or application adapter. Continuation-only restoration costs another 266 source bytes and 2,432 Pure .text bytes, and installs an extra deferred action per entered continuation. It preserves the earlier residual observation in this caller. Neither the observed number nor this experiment specifies which state a general exception handler should see.
