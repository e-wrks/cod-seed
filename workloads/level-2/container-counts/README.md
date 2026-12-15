# Counts under a transaction

[Collections § Container interfaces and collection implementations](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/libraries/Collections.md#container-interfaces-and-collection-implementations)
allows the inventory count to consult the current transaction. In this
example the transaction supplies the number of visible rows for one shop.
The map has no hashing requirement.

Check [Transactions](Transactions.cod) and run it at both compiler widths.
Expect 2, 3, 2 twice. The snapshot has two rows. A third row is visible
locally until that scope ends. [The report](Report.cod) takes the inventory
without selecting the transaction symbol. Its two calls see different
counts through the same method.

- Change only the report's `proc` to `func`. The call to `catalog.len()`
  must fail even though the transaction is supplied.
- Remove the outer installation and the direct call before the inner scope.
  The last report still needs a transaction. Supplying the same spelling
  from a separate module cannot satisfy it.

Run [Tally](Tally.cod) with the [dictionary
method](../bin-keys/README.md#dotted-dictionary-count). Expect 3 twice.
Updating F leaves A, F and B. A function can count those keys without a
transaction even with Inventory in scope. The selected free count gives 97.

## Applied requirement

[Counts](Counts.cod) declares a procedure on an abstract table. It has a
readonly receiver, two type parameters and an independent UInt64 result.
The table exposes no free `len`. [Orders](Orders.cod) reverses its own
parameters when it names that parent. It supplies no count body.

Check and run [CheckOrders](CheckOrders.cod) with both booter widths.
Expect 41 twice. The helper requires a table from String to UInt64 and
does not call the method. Changing the actual to `Orders[String,UInt64]`
must fail at admission. Changing just the return in the driver to
`return pending.len()` demands the missing implementation. Selecting
`len` alone from Counts must also fail.

## Count through a map bound

The [map interface](../../../booter/library/containers/interfaces/__modu__.cod)
declares `const proc map[K,V].len() -> UInt64 where [K,V]`.

Check and run [CheckCounts](CheckCounts.cod) with both booter widths.
Expect 3, 2, 3, 2, 3 twice. The [same report](CountMap.cod) asks each
map for its count. The dictionary has three keys before any transaction
is supplied. [Snapshot](Snapshot.cod) supplies two rows privately.
The caller sees three when it supplies its own transaction and sees
three again after returning from another snapshot.

Remove both lines containing `@visible_rows` from CheckCounts. Its first
call to snapshot can still use the inventory method. The subsequent
direct call to count_bins on that inventory must fail for missing supply,
even with the specialization already available. Changing count_bins
to a function rejects the inventory procedure. For the dictionary-only
control, remove the Snapshot import as well as the inventory calls. Removing the abstract requirement alone prevents both uses
through the bound, even though each concrete type still has a method.

## Count through a set or series bound

Under [Collections § Collection operations](https://github.com/e-wrks/cod-lang/blob/618ca6d22e9882f3108886ec8a249d868da716ee/spec/libraries/Collections.md#collection-operations),
select the type and call `.len()`. The interfaces and concrete collection
modules no longer export a bare `len`. The separate free function used
by [Tally](Tally.cod) still returns 97.

Check declarations and run each of these callers with both pointer widths.

- [CheckSets](CheckSets.cod) expects 33 twice. Both sets start empty.
  A, F, B, F leaves three distinct labels in each. The same
  [count_labels](CountSet.cod) function accepts a hash set directly
  and a tree set through `sorted_set[String]`.
- [The aggregate caller](../containers-bundled-root.cod) expects 1234
  twice. It borrows a tree map through the same [map
  bound](CountMap.cod) as the dictionary and inventory report. Removing
  one entry per collection leaves 0, 1, 2 and 3.
- [CheckSeries](CheckSeries.cod) expects 3. [Samples](Samples.cod)
  describes readings taken at 11, 21 and 31. The procedure requirement
  on `series` permits the concrete function. [samples](CountSeries.cod)
  can therefore query the length from a function.
  Removing the conformance must fail at the bound. Keeping the
  conformance and removing only the method must fail when the body
  calls `.len()`. A constant body still accepts the conforming type.

A plain record procedure returning a count currently stops at its own
declaration. The inventory test above exercises the callable-kind check
with an admitted procedural implementation.
