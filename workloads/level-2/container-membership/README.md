# Inventory membership

[Collection operations](https://github.com/e-wrks/cod-lang/blob/618ca6d22e9882f3108886ec8a249d868da716ee/spec/libraries/Collections.md#collection-operations)
define membership by the presence of a key. Check declarations and run
[CheckLabels](CheckLabels.cod) with both pointer widths. Expect 41 twice.

Both maps store zero at F. Both sets contain F. The query label lives
in a separate region with the other pointer width. [The same two
queries](Queries.cod) read the hash and sorted collections through
their map and set bounds. Removing F makes all four queries false.
[The mutation helpers](Changes.cod) add A and F, reject a duplicate
F and remove F just once. Both sets retain A. Removal uses a writable
target under a readonly owner. Changing the owner of `mark` to
`const owner O` must fail even when its caller has allocation authority.
The tree checks use both infix forms alongside an applicable
[free function](Decoy.cod) that always returns false.

To check the order of selection, reverse the two queries in each
condition. To exercise coincident owner roles, allocate the label in
the same region as the tables. Both variations must keep the result.

[Visibility](Visibility.cod) asks about one bin x in store 17 through
a procedural implementation. The visible row count changes only in
the nested scope. Check and run at both widths. Expect 1, 0, 1 twice.
Remove the outer supply and its first query to check that a successful
inner call cannot supply the final one. Changing `visible` to `has_bin`
in the selection and calls must fail even with a supply. That function
can call a concrete function on a dict but cannot invoke the selected
procedure on this inventory.

## Keeping a borrowed price

[CheckSlots](CheckSlots.cod) borrows a stored zero under a short-lived
query key. The key region ends, the table backing moves and evaluating
a replacement key raises a bounds error. The original slot still accepts
37. A readonly lookup sees it, then the same slot reflects an update to
41. A miss clears the pointer. Expect 41 twice. Switch the selection
from dict to tree_map, retaining the Prices alias, for the sorted case.

For a movement check, link with the [move observer](../../level-3/fixity-expressions/observe_move.c)
and `-Wl,--wrap=mremap`. Expect one reported move before each result.
Changing the lookup inside the short scope to use a readonly table
view must reject the writable binding.

[CheckTreeSlots](CheckTreeSlots.cod) repeats the held-slot check on a
sorted map through the two [bounded helpers](Slots.cod). The helpers
select the operation on map[String,UInt64]. A fixed binding to a
writable table can call either helper. Changing the inner call from
`price_slot` to `read_price` must reject the writable receipt.

For a demand check, keep only the readonly declaration and body in
tree_map. A helper that only calls `read_price` can still read a zero
put under F. Then a call to `price_slot` must fail, even if its result
will only be read. Reversing the two declarations on a complete
implementation preserves both results.

## Updating a price

[CheckUpdate](CheckUpdate.cod) calls [set_price](WriteLabel.cod) on
a tree_map. Reading the key records 1. Evaluating the price replaces
the key field, moves the same region and records 2. The map must store
12 at the original a1. It must have no entry at xx. Check declarations
and run at both widths. With the move observer expect one move and 12
for each owner width. Use `prices.put(read_key(scan), read_value(scan))`
to repeat the check directly. Selecting dict as Prices exercises the
same steps with a hash table.

CheckTreeSlots uses set_price to insert zero and to update the existing
entry. The borrowed slot must still read 41. A readonly receiver or a
receiver under const owner O cannot call the helper, including when
the key is already present.

## Visiting through the interface

[Walk](Walk.cod) passes each offer on to its caller. The map and set
requirements come from containers/interfaces. The client selects each
concrete collection without selecting a free visitor. Check declarations
and run at both pointer widths.

* [CheckVisits](CheckVisits.cod) updates both prices through writable
  loans under a readonly owner. Reading the prices gives 41, 29 in
  insertion order and 29, 41 in key order. The sets give F, A and A, F.
  Expect 41 twice. Making the edit relay's target readonly must reject
  the write even though the caller has a writable table.
* [ExitVisit](ExitVisit.cod) returns from the first callback. The deferred
  print records that callback and one cleanup as 12, followed by the
  returned price 41. Expect this pair twice.
* [CheckVisible](CheckVisible.cod) uses [VisiblePrice](VisiblePrice.cod).
  The single row for x is visible under 1, hidden under 0, then visible
  again. A price of zero still gets a callback. Expect four 41s. Calling
  the function walk_prices in place of the procedure report_prices must
  fail even with a supply. A further call outside the supplying scope
  needs its own supply.

[check-supply.sh](check-supply.sh) repeats CheckVisible with single braces
and with an empty visit. The caller still has its installation after
either supplier. A skipped callback cannot install a value for a later
call after the outer scope ends.
