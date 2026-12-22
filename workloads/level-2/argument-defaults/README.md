# Argument sending and receiving

[CoD v0.4.0, Argument binding and defaults](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#argument-binding-and-defaults)
governs these checks. Use `--check-declarations` and `--run` on each driver.

* `Explicit.cod` prints 42 twice. The local price and the price selected
  through two renames both receive two written inputs. Looking up the missing
  caller price or evaluating the fee division would prevent the result.
* `Overlap.cod` must fail at the second declaration. The longer signature
  also accepts just one UInt32. There is no call to price.
* `CheckSelection.cod` prints 41 five times. An exact UInt32 wins even
  with a default. Written values can change positions, and an explicit
  request for the second slot takes its default. Through two renames,
  one supplied base chooses the method using fewer defaults. The other
  method needs no lookup of `unknown` when both operands are supplied.
* `Conflict.cod` is ambiguous. Each candidate wins on one written
  value. The number of defaults cannot break that disagreement.
* `Duplicate.cod`, `Unknown.cod`, `Order.cod`, `Required.cod` and
  `Extra.cod` reject a repeated parameter, an unknown label, a positional
  value after an out-of-order label, a request for a required parameter
  and a third argument to a two-parameter function, respectively.
* `Null.cod` passes an explicitly owned null to a nullable UInt64 input.
  It prints 41 without consulting the missing caller name.
* `CheckMode.cod` prints 22, 21, 22, 11. The first pair prepares
  the snapshot under the inner installation. The second pair reads it
  on entry. Only the transferred calls see the outer 1 in the body.
  `NoSurvivor.cod` must reject the entry read without a surviving supply.
* `Deferred.cod` prints 22 then 12. The immediate call uses 2 twice.
  The deferred call saves 1 at registration and reads 2 on entry.
* `Shadow.cod` prints 44. Both defaults through the façade use the
  original symbol, renamed separately by provider and caller. The
  caller's distinct mode is 9. `ShadowMissing.cod` must reject for
  missing supply. `ShadowExplicit.cod` prints 21 without that supply.
* `LocalPrice.cod` prints 4444, 7777, 33. The imported and local
  prices read each caller's live base. In each case the second
  parameter takes its value from the first receiving slot.
* `Trace.cod` prints 2112. The two written calls append 1 then 2 to
  the log. Their labels send 2 to the left and 1 to the right. The
  caller default sees 12 and the definition default copies that slot.
* `Bill.cod` prints 41, 41, 40, 17. The same arithmetic defaults use a
  live local and an earlier parameter locally and across two renames.
  Supplying the charge skips a division by zero. `Fail.cod` checks,
  then fails during initialization with status 70 at the division in
  `Royalty.cod`. Its byte offset exceeds the length of the caller.

## Labelled loans

Run [loans.sh](loans.sh) with an optional booter path. It checks
declarations, C provider generation and execution for the following
calls. The movement observer needs Linux mremap.

* [CheckLabels](../bin-keys/CheckLabels.cod) selects Stock.first_hash
  under another name. The first parameter receives A1 in both labelled
  orders. A distinct brand sent first to `b` must be diagnosed on that
  operand as parameter 2. Unknown, repeated and missing inputs fail
  before execution.
* [CheckLoans](CheckLoans.cod) sends F and 17 first, both to `b`.
  A1's first byte and the first word are 65 and 41 with both local
  and imported declarations.
* [ScanLoans](ScanLoans.cod) selects A1 before rebinding its slot to
  F and moving the region. The comparison sees two different spellings.
  The two steps leave 12. [SharedLoan](SharedLoan.cod) lends 17 to
  `b` before the second expression moves the region, writes 41 to the
  original target and lends 31 to `a`. The result must be 3141.
  Supplying two owners for the same role fails. With a nullable input
  the earlier loan must still see the write of 41 after growth.
* [LexicalReturn](LexicalReturn.cod) lends two variables to the same
  imported function in both argument orders and through a relay.
  [The forwarding driver](../loan-forwarding/regional.py) forces a move
  before the caller changes the first word. All three loans read 41.
* [ReturnedLoans](ReturnedLoans.cod) borrows the first word directly,
  through reversed labels and through a forwarding function. A second
  function returns nullable loans. After movement each live loan sees
  41 and the explicitly absent target stays absent. Repeat with the
  formal providing the result owner declared second. Swapping only
  the labels in the relay would return the wrong owner and must fail.
* [PrepareLoans](PrepareLoans.cod) logs each written index and a 9 on
  cleanup. Success gives 1929. A bounds failure at index 3 gives 39 or
  1939 depending on which input failed. The result remains 41 on both
  failures.

The [split reader](../../level-3/reader-adapters/trials/split.sh)
also reverses sends to a view factory and an imported consumer whose
other loan may share either role of the view.

## Custody of a transferred region

The [transfer contract](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/ResultsAndCleanup.md#explicit-tail-transfer)
keeps a successful preparation pending throughout the drain. Link the
existing release observer to distinguish entry, abandonment and disposal.
Use a writable stage directory in `$stage`.

```sh
d=workloads/level-2/argument-defaults
build/checked/bin/cod-booter "$d/OwnedDrain.cod" "$stage/drain.o"
.deps/llvm/bin/clang -O1 "$stage/drain.o" "$d/../tail-transfer/release.c" \
    -Wl,--wrap=cod_lang_region_release build/lib/libcod-runtime.a -o "$stage/drain"
"$stage/drain"
```

Each successful translation below must produce exactly one `release`.
The callee prints 5 when its body begins. The arithmetic faults have
status 70. Compare their diagnostics on stderr separately from stdout.

| Driver | Observed stdout with the observer | Reason |
| --- | --- | --- |
| OwnedDrain | 3 5 release 17 | The deferred handler cleared the queue. |
| OwnedResidual | release 41 | A residual failure prevented entry. |
| RestorePending | 3 5 release 17 | A failed replacement was recovered locally. |
| ReplacePending | 6 release 9 | A successful new transfer displaced the first. |
| OwnedCancel | release 73 | A replacement return skipped the failing initializer. |
| OwnedPrepareFail | release | Caller preparation failed before the holder passed custody. |
| OwnedTailFail | release | The first initializer failed after entry took custody of the later input. |

`Expired.cod` rejects a deferred read of the disarmed holder.

## Observable order and failure destinations

* `CheckOrder.cod` prints 1234, 1111, 1234. Two explicit calls write 1
  and 2 in source order. The caller defaults append 3 then 4, even
  though the explicit request names the fourth parameter. At entry
  the charge reads 1234 and 123 from the initialized slots. Supplying
  both operands on the next call leaves the log alone. `FixedLog.cod`
  must reject the updates through a fixed local.
* `Before.cod` prints 5, 7, 1. A failed read in caller preparation
  preserves the first write and skips both the last write and entry.
* `Handlers.cod` prints 5, 7, 91, 5, 7, 41. Only the ordinary call
  catches the entry failure locally. After transfer the surviving
  handler observes the old result. With the release observer each
  result has a single release immediately before it.
* `Cleared.cod` prints 3, 5, 7, 3, 41. Clearing the deferred failure
  preserves the pending call. The observer adds a release before
  each result, even when initialization fails before the owned input.

## Movement and depth

`Moved.cod` prints 18, 18, 42 for each regional width. A saved
offset of 1 accompanies the selected loan. Ordinary entry sees 17.
Rebinding and moving leave the transfer pointing to the original 17.
Updating that target during cleanup changes its value to 41.

Compile `Depth.cod` to an object and use the observer below. Direct
hosting would print a zero at every entry. The nonzero results must
be 210, 21000000, 41 and 41. Compare the sampled native stack span
for 21 and 2000001 entries, on both normal and failing completion.

```sh
b=build/checked/bin/cod-booter
d=workloads/level-2/argument-defaults
"$b" "$d/Moved.cod" "$stage/moved.o"
.deps/llvm/bin/clang "$stage/moved.o" workloads/level-3/fixity-expressions/observe_move.c \
    -Wl,--wrap=mremap build/lib/libcod-runtime.a -o "$stage/moved"
"$stage/moved"
"$b" "$d/Depth.cod" "$stage/depth.o"
.deps/llvm/bin/clang -O1 "$stage/depth.o" "$d/../tail-transfer/observe.c" \
    -Wl,--wrap=printf build/lib/libcod-runtime.a -o "$stage/depth"
(ulimit -s 512 && "$stage/depth")
```
