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
