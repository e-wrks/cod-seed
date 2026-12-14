# Argument sending and receiving

[CoD v0.4.0, Argument binding and defaults](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#argument-binding-and-defaults)
governs these checks. Use `--check-declarations` and `--run` on each driver.

* `Explicit.cod` prints 42 twice. The local price and the price selected
  through two renames both receive two written inputs. Looking up the missing
  caller price or evaluating the fee division would prevent the result.
* `Overlap.cod` must fail at the second declaration. The longer signature
  also accepts just one UInt32. There is no call to price.
