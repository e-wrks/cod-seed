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

Run [Tally](Tally.cod) with the [staged dictionary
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

Use the dictionary method above and add this requirement after the
declaration of map in the same staged containers/interfaces.

```cod
export proc const map[K,V].len() -> UInt64 where {K,V};
```

Check and run [CheckCounts](CheckCounts.cod) with both booter widths.
Expect 3, 2, 3, 2, 3 twice. The [same report](CountMap.cod) asks each
map for its count. The dictionary has three keys before any transaction
is supplied. [Snapshot](Snapshot.cod) supplies two rows privately.
The caller sees three when it supplies its own transaction and sees
three again after returning from another snapshot.

Remove both lines containing `@visible_rows` from CheckCounts. Its first
call to snapshot can still use the inventory method. The subsequent
direct call to count_bins on that inventory must fail for missing supply,
even with the specialization already available. Changing only count_bins
to a function permits the dictionary call and rejects the inventory
procedure. Removing the abstract requirement alone prevents both uses
through the bound, even though each concrete type still has a method.
