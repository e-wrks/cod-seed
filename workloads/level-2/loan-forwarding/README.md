# Forwarding a borrowed output

[Read](Read.cod) borrows a regional word holding 17. [Write](Write.cod)
passes that target on to a second procedure. Expect 41 with each store
width, including when neither owner role grants allocation authority.
Run from a built checkout with the default compiler pointer width.

```sh
bash workloads/level-2/loan-forwarding/check.sh build/checked/bin/cod-booter
```

The script checks declarations, emits providers and runs the clients.
For both owner permissions it compares imported, local and lexical
cases with a direct store and a relay. Neither an unused region nor an
unused product in the provider can change the result.

[Move](Move.cod) passes two fields of one row under independent roles.
Allocation through V moves the backing before the write through A.
The observer must announce movement before each 41. When allocation
fails the output stays 17. Both neighbours must keep their values.

[BorrowedTrace](../container-membership/BorrowedTrace.cod) changes
the caller's trace in a direct or forwarded visit. The first price
returns out of the callback. Cleanup reports 12 exactly once before
the caller sees 41. [CatchTotal](../container-membership/CatchTotal.cod)
sums 2 and 3 in the handler's own slot. Returning a reference to
that slot as a caller-owned result must fail.

[Shared](../borrowed-text-field/Shared.cod) tests the same owner for a
record and its replacement spelling, in both formal orders. The saved
target stays readable after movement. The script also checks refusal
at the fresh String allocation, separate from refusal to grow an array.

See CoD v0.4.0 [direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#direct-lexical-access)
and [backing movement](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Regions.md#graph-edges-and-backing-movement).

## Prepared loans across growth

[Prepared.cod](Prepared.cod) passes one field twice. The deferred call
saves 17 by value and retains the selected target for its second argument.
After growth and a write, the caller prints 9 and the call prints 17 and 47.
A later rebind to a different row containing 79 leaves the selection intact.
A deferred block reads both arguments at exit and gives **9 47 47**.

Run [regional.py](regional.py) after selfcheck. It links the seed and both
booters' bitcode with the existing movement observer, checks the full output
and counts the successful large moves. The clients change the region's
pointer width, keeping the compiler's lexical width fixed.

```sh
ulimit -c 0
ulimit -s 65536
python3 -B workloads/level-2/loan-forwarding/regional.py
```

* Growth in the third argument gives **17 17 12 9** for an immediate call
  and **9 17 47 12** for a deferred call. When growth also changes the
  field to 23, preparing the value first gives **17 23 12 9**. Writing
  the labelled growth argument first gives **23 23 12 9**. Failed
  argument preparation leaves the field at 17 and registers no call.
* The original Move and a forwarding helper give **41 41 17 17**.
  Growing on the right of a write through a borrowed record field also
  preserves the destination. The additional scalar `output <- grow(last)`
  test runs on the trusted seed alone. Checked code generation for this
  particular destination has a separate movement defect.
* The whole-row deferred call runs through both booters' bitcode commands.
  Their declaration and provider checks still report incomplete completion
  coverage for this form. The scalar case also runs declaration checking.

The governing CoD v0.7.1 rules are [argument binding and defaults](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#argument-binding-and-defaults),
[deferred registration and execution](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#deferred-registration-and-execution)
and [graph edges and backing movement](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#graph-edges-and-backing-movement).
