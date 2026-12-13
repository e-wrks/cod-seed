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

These check the concrete receivers. Calling through an abstract map
requirement needs a separate test.
