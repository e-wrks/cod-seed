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
