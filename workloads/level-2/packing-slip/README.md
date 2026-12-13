# Pairing packing slip labels with quantities

[CheckPacking](CheckPacking.cod) reads the labels AFBF in order and the
quantities 11, 17, 29, 17 in a separate region. The total is 74. Filtering
for F gives 34. With only AF, traversal stops after two rows and the
contribution of F is 17. An empty label string gives zero.

[Rows](Rows.cod) declares the two item types explicitly. It requires a
Rune source and a UInt64 source. [Quantities](Quantities.cod) publishes
both its nominal relation and its own cursor. Removing just the relation
must fail at the call even though the cursor is still available. Changing
the second bound to Iterable[Rune] must also fail there.

Use both booter commands at each pointer width. Expect 41 twice when
running. The trusted seed currently stops at the named array relation.
See [Collections, Iterables and zipped traversal](https://github.com/e-wrks/cod-lang/blob/618ca6d22e9882f3108886ec8a249d868da716ee/spec/libraries/Collections.md#iterables-and-zipped-traversal).
