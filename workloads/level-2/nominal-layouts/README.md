# Reading nominal layouts

Run `sales.sh path/to/cod-booter` from this directory. The script checks
and runs variants of [CheckAmounts](../../level-1/modules/CheckAmounts.cod)
with both regional pointer widths. The direct case on the imported Sale
must return 4200 for Recorded and 7 for Pending. The renamed Ticket
uses an explicitly readonly loan and a second payload field after a
distinct register number. The Linux movement observer forces the intervening array allocation to
move the checkout before the case. Both widths still return 4200. A
receipt for the unrelated Discount field amount must fail.

[CoD v0.4.0 Storage](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#nominal-declarations-and-construction)

## Storage parents

Run `parents.sh path/to/cod-booter` for the original
[ordinary construction](../ordinary-construction) drivers and the cases below.

* [Branch](Branch.cod) gives 673, 783 and 893. Three paths through
  nested conditionals delegate with 5, 6 and 7. The grandchild uses
  both inherited levels. Writing through a Key loan changes the same id
  seen through TaggedKey and Label, while depot and tag keep their values.
* [Shadow](Shadow.cod) checks the two distinct ids, 7 and 9. Changing the
  child id to 11 leaves 7 visible through the readonly Key loan, giving 711.
* [Read](Read.cod) selects only TaggedKey as Ticket from
  [Issued](Issued.cod). The private Key prefix and public tag give 79.
  A failed parent assertion and a failed cleanup each preserve 41.
  The writable variant gives 119, 41 and 41. A readonly loan denies that write.

The script also exercises a departing branch and rejects a bypass, a
possible second call after a join and an inherited read in a parent
argument. Selecting Ticket grants neither the private name Key nor a
bare value call. A field initializer cannot silently omit the parent.

The current profile supports one defining constructor per product,
declared after its parent's constructor in the same module. Delegation
is a statement in a block or conditional arm. The provider supplies the
entry for a selected derived type with positional UInt64 inputs.
The consumer uses the declaring product's field offsets. These lexical
products use the booter's internal word layout.

[CoD v0.4.0 Storage § Nominal declarations and construction](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#nominal-declarations-and-construction)
and [Modules § Visibility and family identity](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Modules.md#visibility-and-family-identity)

## Borrowing a constructed product

Run `bash workloads/level-2/nominal-layouts/arguments.sh` from the repository
root to check declarations, provider emission and execution on both installed
booters. An optional booter path selects a single generation.

- Passing a constructed Key to a function gives 7, just like field initialization.
  In [Shadow](Shadow.cod) the Key view reads 7 and the TaggedKey view reads 11.
  Passing the child or the alias to a Key parameter gives 711. Passing the child
  to a TaggedKey parameter gives 1111.
- In [Branch](Branch.cod), updating the second Key field through a writable
  parameter changes the original Label. The child, intermediate and parent views
  agree on the new id. Local and imported calls give 673, 783 and 893.
- The renamed [Issued](Issued.cod) trial prints the original id 7 once at entry
  and observes 89 after the update. The two failed constructions preserve 41
  and skip entry. A separately constructed target retains its own id.
- A parent view cannot regain the child type or discarded write access. The
  suite also checks conflicting owners, departure from the owning scope,
  unrelated records and identical declarations from a second module.

The tests bind the constructed target to a lexical reference before the call.
Direct construction inside an argument and explicit regional placement of an
ordinary product constructor remain outside this profile.
