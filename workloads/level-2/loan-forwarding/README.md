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
