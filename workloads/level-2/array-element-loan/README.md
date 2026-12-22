# A live count and its starting value

[CoD v0.7.1, Indexed storage and traversal](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/libraries/Collections.md#indexed-storage-and-traversal)
and [Binding, access and placement](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#binding-access-and-placement)
govern [Counts.cod](Counts.cod). The local reference receives an indexed read
of an addressable builtin element. Writing through either spelling updates
the same element. The separate value stays 17. The program prints 9, 41, 17.

Run from the repository root after the regular build and selfcheck.

```sh
python3 -B workloads/level-2/array-element-loan/check.py
```

Pass a single driver path to replay just that stage. Each checked booter
checks declarations, emits providers, bitcode and an object, and runs the
caller. The runner also links the bitcode with the existing movement observer.
It checks the bound once via an index expression that prints 5. A failing
index then reaches the default bounds handler and prints 91. The rejected
programs check the location and reason and leave no output.

The [backing movement](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#graph-edges-and-backing-movement)
cases force growth between reception and use at both regional widths.
Changing the index preserves the selected second element. Replacing the
array binding leaves the loan with the original array and the replacement
at 53. Deferred reads observe the writes in cleanup order.
The Linux replay also grows an ordinary lexical span between
selection and use. Expect 9, 41, 17 on the straight path and 17, 9, 41
with deferred reads and writes. A copy made before growth also sees 9.

The scope is an inline UInt64 element with a UInt64 index. A grouped
scalar, an ordinary value result and a user-defined value-returning
`([])` each retain the independent 17, 9, 17 trace. Trusted seed translation
covers the valid inputs except the instance `([])` declaration, which
belongs to the checked tests here.

## Recovery array and indexed value transfer

[Recovery.cod](Recovery.cod) reduces the return recovery table used while
checking multiple failing generic demands. A procedure replaces a
zero-length array through its caller's slot. The caller must read 3.
A second test writes a row while evaluating its input grows the same
backing. The immediate reads must give 17 and 41.

Run on Linux with the matching runtime. The [driver](recovery.py) links
the existing movement observer and checks both with and without an
unrelated allocation, with sum, ordinary record and C record layouts.

```sh
python3 workloads/level-2/array-element-loan/recovery.py build/bin/cod-booter
python3 workloads/level-2/array-element-loan/recovery.py build/checked/bin/cod-booter
```
