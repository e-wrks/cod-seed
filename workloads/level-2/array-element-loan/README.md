# A live count and its starting value

[CoD v0.7.3, Indexed storage and traversal](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/libraries/Collections.md#indexed-storage-and-traversal)
and [Binding, access and placement](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Storage.md#binding-access-and-placement)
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

The [backing movement](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Regions.md#graph-edges-and-backing-movement)
cases force growth between reception and use at both regional widths.
Changing the index preserves the selected second element. Replacing the
array binding leaves the loan with the original array and the replacement
at 53. Deferred reads observe the writes in cleanup order.
The Linux replay also grows an ordinary lexical span between
selection and use. Expect 9, 41, 17 on the straight path and 17, 9, 41
with deferred reads and writes. A copy made before growth also sees 9.

[Index domain and element representation](../../../design/ArrayIteration.md#index-types-and-element-representation)
are independent. The matrix changes just the axis and coordinate of
Counts to UInt8, UInt32, Axis32 and Axis64, in named and intrinsic
arrays. It checks the three lossless unsigned widenings, rejects a
foreign brand or narrowing and checks write access through the loan.
A separate set varies the element to UInt8 or UInt32 with a UInt64 axis.

[Rows.cod](Rows.cod) transfers and inspects a sum. A correctly typed
coordinate selects the same slot both times. The negative cases isolate
each use. [Before.cod](Before.cod) prints 71 from the coordinate and 73
from the input. The valid write prints 71 73 41. On a bounds failure,
71 91 17 shows that the input never ran and the old value survived.
[Pick.cod](Pick.cod) grows the same owner while computing the coordinate.
The coordinate prints 71 once. The selected second element changes from
17 to 41, and the first stays 17. Both regional runs must move. The
lexical run moves on each booter and stays fixed on the seed.
In the second version the coordinate rebinds the array to a single
element containing 53. The helper sees that replacement. Only the
original array admits index 1 and receives the write, giving 71 17 41 53.

[Cells.cod](Cells.cod) checks that reading and writing the middle byte
preserves its neighbors after a move. It prints 9 5 41 17. A copy still
reads 9 after the original binding selects the first byte, giving
9 41 9 17. The trusted seed keeps fixed lexical storage for this rebind.
The regional controls repeat the middle write at both owner widths with
UInt8 and UInt32 elements. A packed byte sent to an ordinary lexical
word formal or rebound to a word cell must stop at the incompatible use.

A grouped scalar, an ordinary value result and a user-defined value-returning
`([])` each retain the independent 17, 9, 17 trace. Trusted seed translation
covers the valid inputs except the instance `([])` declaration, which
belongs to the checked tests here.

## Saved indexed rows and fields

Run `python3 -B workloads/level-2/array-element-loan/saved.py` on Linux.
The same stage paths as above can be supplied individually. The
[position and layout decision](../../../design/OwnerRelativeReferences.md#indexed-row-follow-up)
applies to the following callers.

* [SavedField.cod](SavedField.cod) keeps the middle field of the second
  row. A later write is visible through its alias. Writing through the
  first binding preserves the tag, tail and next row, giving 59 7 23 19 41.
  Repeat with a growing input, with and without an unrelated borrowed
  word, and with UInt8, UInt32 and UInt64 in CoD and C layouts.
  Replacing the array after selection keeps the update on the original
  row and leaves 53 in the replacement.
* [ReadonlyField.cod](ReadonlyField.cod) observes a write made through
  the original array. The readonly reference sees 59. A grouped scalar
  or independent value keeps 41. Reject a stronger annotation at the
  binding and a write through the inferred readonly loan at the write.
* [SavedDestination.cod](SavedDestination.cod) rebinds the name while
  preparing the input. Under [CoD v0.7.3 Transfer](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Transfer.md#selecting-the-operation)
  the write still goes to the original row. Expect 17 17 23 for ordinary
  transfer, 17 17 64 for augmented transfer, and 91 17 17 41 on departure.
  When growth happens after receipt instead, a transfer result and its
  alias both see 89. The grouped transfer and its copy still read 23.
* Pass the saved field to an ordinary lexical formal. A compatible
  write gives `73 73 19 7 41`. Passing independent bits gives
  `59 59 19 7 41`. The booters must refuse a loan of a packed
  one- or four-byte C field to a word formal, including through
  an alias or a borrowed transfer result.

The trusted seed uses fixed storage in these tests and does not translate
the augmented variant. Whole C row reception is seed-only. The checked
drivers exercise a saved whole CoD row and individual fields of both
layouts. Movement checks use the existing backing observer.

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

## Saved projection receipt

Run [receipt.py](receipt.py) on Linux with the matching runtime.
The seed clients keep a regional row or one of its fields through
growth at both pointer widths. The selected cell observes 59 and the
reverse transfer writes 23. Other clients grow inside the receiving
call. The lexical seed controls use fixed storage.

The checked clients keep an optional field selection from a CoD or C
row. After a move, the present arm reads 59 and writes 73 through the
loan. The absent arm prints 91 and leaves the later 59 untouched.
The surrounding bytes and the next row distinguish a field access from
an overwide word access. A copy keeps its selection when the first
pointer changes. A declined guard preserves the original case subject.
The runner also checks refusals before publication in each driver mode.

```sh
python3 workloads/level-2/array-element-loan/receipt.py
```

## Saved field expressions

Run [expressions.py](expressions.py) after the regular build and
selfcheck. A conditional borrows one of two named fields. A rebind
returns the new selection. Both original names then change and the
backing grows. The first selection sees 59 and writes 23 to row one.
The second sees 41 and updates row two. The intervening bytes and
next tag must survive. Grouping the rebind retains an independent 41.
These follow [CoD v0.7.3 binding, access and placement](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Storage.md#binding-access-and-placement).

The trace prints 71 once for the test and either 73 or 79 for the
reached arm. The indexed input prints 67 once and a write through
the rebound name gives 37 before either name changes. A return in
place of an arm can leave before any growth. Use the move observer
for the checked lexical clients and for the regional seed clients
at both pointer widths. The lexical seed controls stay fixed.

```sh
python3 workloads/level-2/array-element-loan/expressions.py
```

[case_results.py](case_results.py) compares the same direct and
borrowed case selections. The C byte field must give `59 7 23 19 7 41`
after a small allocation and after a move. On the second arm the
write belongs to the next row. Grouping the result keeps an
independent 41. The subject prints 71 once. Only a true pattern
runs the declining guard, which prints another 71. Only the reached
coordinate prints 1 or 2. In the booter a break saves its position
before the finalizer changes the source slot and prints 83.
See [CoD v0.7.3 case heads and control](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Source.md#case-heads-and-control).

```sh
python3 workloads/level-2/array-element-loan/case_results.py
```

[nested.py](nested.py) combines both orders of nested `if` and `case`
with fresh references, existing slots and retained rebind results.
The first C byte field must give `59 7 23 19 7 41`, including when
the other arm returns. A grouped value stays at 41. The coordinate
prints 1 once. A catch can supply the selected field. Neither arm
can grant stronger access or extend an enclosing pattern's lifetime.

In [CleanupJoin.cod](CleanupJoin.cod) cleanup moves the backing and
changes the source slot. It prints the old destination and 83 before
delivery. The later write must still reach row one, giving the full
trace `11 83 59 11 23 73`. A return during cleanup gives only `11`.
The formal controls compare lexical and regional storage at both
regional widths. The trusted seed exercises protected tails and
moved regional fields separately from its fixed lexical row storage.
For protected tails the seed moves the lexical word cells and keeps
the lexical `Numbers` array fixed. Both must preserve the same writes.
Its case breaks cannot carry a value.
See [CoD v0.7.3 case control](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Source.md#case-heads-and-control)
and [reference delivery](../../../design/Results.md#reference-initialization-and-rebinding).

```sh
python3 workloads/level-2/array-element-loan/nested.py
```

### Regional field receipt

[RegionalField.cod](RegionalField.cod) saves a projection, rebinds the
live reference to the next row and replaces the array. Growth moves the
original targets. The trace `59 73 23 19 7 29 19 53` checks both directions
of the writes, the neighboring cells and the replacement. The coordinate
variant changes the array during indexing and prints 71 exactly once.
The test links the movement observer and also runs small controls.

Use CoD v0.8.0 [Binding, access and placement](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Storage.md#binding-access-and-placement)
and [Graph edges and backing movement](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Regions.md#graph-edges-and-backing-movement).
See [the slot and target decision](../../../design/OwnerRelativeReferences.md#rebinding-permission-belongs-to-the-slot).
Both drivers exercise CoD records and initialized CoD and C arrays.
The trusted translator also accepts the standalone regional C construction.

```sh
python3 workloads/level-2/array-element-loan/regional_fields.py
```

### Regional pointer receipt and rebinding

Clear a pointer, rebind it to a field and move the region. A write of
59 through the array must reach the selected field. A write through
the present arm must give `59 7 23 19 41` with neighboring cells intact.
Readonly receipt gives `59 7 59 19 41`. A still empty slot gives
`91 7 59 19 41`. The call controls distinguish forwarding a cleared
pointer from preparing a deferred call before the clear.

Use CoD v0.8.0 [Binding, access and placement](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Storage.md#binding-access-and-placement)
and [Graph edges and backing movement](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Regions.md#graph-edges-and-backing-movement).
See [pointer initialization and rebinding](../../../design/OwnerRelativeReferences.md#pointer-initialization-and-rebinding).
The trusted translator runs valid clients. The booters also check
readonly, type, owner and independent-value refusals.

```sh
python3 workloads/level-2/array-element-loan/regional_pointers.py
```

### Scoped handlers reading regional fields

The [scoped field workload](scoped_fields.py) installs a local procedure
that reads a regional field or a present-arm binding. After clearing the
original pointer, growing the region and writing through the array, the
arm still reads 59. A null arm prints 91 without entering the handler.
A live reference rebound between calls gives 59 then 41. The adjacent
cells, two-owner and shared-owner controls check width and placement.

CoD v0.8.0 [Direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Calls.md#direct-lexical-access)
and [Graph edges and backing movement](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Regions.md#graph-edges-and-backing-movement)
govern the [captured slot and target](../../../design/CallEntry.md#capturing-a-nullable-binding).
Run both booters for handler execution and readonly refusals. The seed
runs the corresponding supplier reads and reports unsupported captures.

```sh
python3 workloads/level-2/array-element-loan/scoped_fields.py
```

[BorrowedReturn.cod](BorrowedReturn.cod) keeps the selected word through
a growing cleanup. CoD v0.8.0 [callable results](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/ResultsAndCleanup.md#establishing-a-callable-result)
and [scalar reception](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/ResultsAndCleanup.md#scalar-result-reception)
govern the [result position](../../../design/Results.md#returning-a-managed-reference).
The caller and its original reference must both see the later write, giving
`73 78 59 59`. An ordinary or deferred reader instead prints `73 78 81 59`.
The runner compares explicit and named selections, checks incoming pointer
presence without growth, and counts moves separately from the program trace.
An independent argument must still read 41 before cleanup. A cleanup
returning null cancels the pending selection and leaves the original at 59.
For a reached null arm the seed exercises `if` and the booters exercise
a constant `case`. An effect prints 88 before the null is delivered.
The seed does not admit the corresponding null case arm. The checked
drivers refuse the mixed nullable conditional and dynamic mixed case.

```sh
python3 -B workloads/level-2/array-element-loan/borrowed_positions.py
```

### Discarding a nullable name

[DiscardedPointer.cod](DiscardedPointer.cod) prints 91. The statement
`p;` drops the view. CoD v0.8.0 [scalar reception](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/ResultsAndCleanup.md#scalar-result-reception)
and [explicit discard](https://github.com/e-wrks/cod-lang/blob/v0.8.0/design/SymbolicDynamicScope.md#void-inference-and-explicit-discard)
govern the [result request](../../../design/Results.md#discard-and-reception).

[discarded.py](discarded.py) exercises cleared and copied slots, a
formal, reached and skipped arms, iteration and the empty-range arm.
Discarding the result of `p:UInt64` still requires reading its input.
The catch prints 81 before 91. A discarded write must leave 59, and
the failing indexed read must evaluate its coordinate once and print
`71 81 91`. A deferred print follows 91. The iteration control observes
the temporary binding inside the loop.

```sh
python3 -B workloads/level-2/array-element-loan/discarded.py
```

### Comparing scalar reference selections

These observations cover v0.8.3. Under the [revised rule](../../../design/OwnerRelativeReferences.md#reference-identity-and-absent-targets),
independent formal owners require proof of equality before reference
comparison. Mixed-owner null comparisons become static errors. The
existing runtime results below do not demonstrate that rejection.

Under [CoD v0.8.3 reference identity](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Source.md#symbolic-tokens-and-operations),
clearing a pointer keeps its owner. The five tests in [identity.py](identity.py)
compare the cleared selection with contextual and qualified null, itself
and a second pointer. All five print 41, with or without an unrelated
aggregate formal. Two nulls passed to different formal roles give 41 when
the actual owner is shared and 91 when it differs. A negative comparison
against another owner's null still permits a null exception on a later read.

The movement tests print 71 while evaluating the right operand. In each
moving run the [observer](../../level-3/fixity-expressions/observe_move.c)
must report one large move. The saved left selection compares equal to a
kept alias after rebinding and unequal to a different row with the same
payload. The two region widths exercise CoD and C field layouts. The
smaller twin must give the same answer without a large move.

Run from the repository root after selfcheck, optionally passing a driver
path to run just one stage.

```sh
python3 -B workloads/level-2/array-element-loan/identity.py
```

The two booters check declarations, providers, both emission paths and
hosted execution. Independent bitcode and object links each run with the
observer. The trusted seed translates the supported clients to bitcode.
Its current capture limits exclude the two nullable formal callbacks
and the installed procedure capturing input loans. The booter refusals
check independent values, unqualified nulls without a peer, grouping
that requests a value and a write through a readonly target.
