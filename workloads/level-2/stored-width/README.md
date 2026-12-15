# Stored values

From the root with a Linux bootstrap, run the following with each installed booter.

```sh
w=workloads/level-2/stored-width
bash "$w/actions.sh" build/checked/bin/cod-booter
bash "$w/reader.sh" ../cod-effects/papers/examples/dependent-rules build/checked/bin/cod-booter
```

[Capture](Capture.cod) invokes an action returned by a factory from inside a
synchronous supplier. Expect 61 then 0. The second receiver must stay idle.
The script also moves the region, calls twice and checks the single cleanup.
[Offset](Offset.cod) reads the second byte from a callable record directly.
Expect 61 then 41. Vary the field width and the next record independently.

The [manifest edit](manifest.diff) applies after the five-rule copy edit in
[the declarative trial](../../level-3/declarative). Use the same dependent-rules
reference from cod-effects 3194180. Compare all 15 probes, 21 declarations
and eight trivia cases. The action comes straight from the factory and uses
the original byte settings. This control rebuilds it for each declaration,
so it needs a writable input and allocation in the grammar owner. The earlier
retained plan and its measurements remain a separate comparison.

## Price slots

Run `bash "$w/maps.sh" build/checked/bin/cod-booter` from the same root.
The script uses the [existing slot callers](../container-membership)
on both dict and tree_map. A UInt32 amount may update a UInt64 price
directly, through a UInt64 relay or from a UInt32 relay. See CoD
[v0.4.0 numeric conversions](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#numeric-conversions).

For an actual UInt32 slot check zero, 37 and 41 across the end of the key
scope, forced growth and a failed rebind. A second key to the left of F
retains its maximum UInt32 price after removing F. The script checks both
regional widths, a readonly write and incompatible values, including a
UInt64 amount small enough to fit in UInt32.
The one-row relay must give 1. Both orders of the exact and folded
key comparisons must also pass with UInt32 prices.

## Packing slip

Run `bash workloads/level-2/stored-width/iterators.sh` with the booter path.
The first edit changes quantities to UInt32 and keeps the independent
totals at 74, 34 and 17. The next edit starts again from the original
UInt64 caller. A procedural cursor reports each advance. A function
cannot drive it. A procedure prints the indices 0 through 3 twice,
0 and 1 for the short prefix and nothing for the empty input. Returning
the first 11 skips advance.

The separate synchronous Line visitor lends a readonly count of 17.
The callback can return the outer 73 loan. Replacing that return with
the shorter lived count, or writing through the offer, must fail.
The zip driver itself uses independent items.

## Vector cells

Run `bash workloads/level-2/stored-width/vectors.sh` with the booter path.
Use the [append observer](../vector-append-observer.c) for both regional
link widths. The original byte loan, its explicit readonly annotation
in work and the UInt64 variant each retain 19 after a refused growth.
The retry appends the old first value and then overwrites the new first
cell with 31. A request for a writable loan or a different owner fails.

The [pointer edit](pointers.diff) starts with F and null. The public
indexed read must distinguish 17 and absence after the refused append.
After B and F are appended, the second slot is still absent and B has
29 units. Updating the original F makes both occurrences sum to 82.
The controls include a named null, a local holding and rebinding the
result, and rejection of wrong-owner null and readonly target writes.
The [catalog](../catalog-vector-prefix.cod) continues to reserve its
own space before publishing the prefix.

The CoD compiler checks the nullable readiness assertion on raw cells
inside the generic indexed read and prefix copy. It requires the same
element type, access and owner. Only initialized slots may be asserted.
The trusted seed can load this library and run the byte, word and
reference probes. Reaching the nullable path is outside its execution
profile. See [vector slot loans](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Collections.md#detached-deque-items-and-vector-slot-loans).
