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
root to check declarations, provider emission, object generation and execution on both installed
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

## Constructor placement

The same script passes a Key directly to `id` or first binds it to a reference.
All eight combinations of these calls, lexical or regional placement, and
`make Key(7)` or field initialization give 7. The four constructor calls on
the renamed Ticket give 79, 41, 41. A separate imported Key consumer prints
7 only on successful completion, including the parent’s cleanup.

[Prepare](Prepare.cod) names the last parameter first. A refused reservation
prints only the capacity marker 1 before returning 41. An assertion in the
first written operand gives 0, 2, 41. A failing constructor gives 8, 3, 2, 41.
Success gives 7, 3, 9, 37. Only the consumer prints 9.

[Move](Move.cod) forces growth during argument preparation and again between
the completed Key and its use. The linked observer forces two moves per
owner width (32 and 64), and the result stays 77. The script also moves a
Label after borrowing its parent and moves a Ticket before reading both fields.

The current regional constructor path requires a writable region holder and
the same full-word field layout through the entire parent chain. The entry
takes independent scalar arguments and has no explicit destination owner role.
It can pass an initialized field to a reader. Allocating through that field
while the entry or a parent’s cleanup still holds field addresses remains
outside the profile. The same allocation after publication observes the
owner’s capacity and returns 41 on refusal. The script also checks that a
narrow field in a private parent blocks regional construction even when
padding preserves the overall extent. A general owner parameter as the
destination of these constructors remains outside this path.

See CoD v0.4.0 Storage
[Nominal declarations and construction](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#nominal-declarations-and-construction)
and [Member type inference in make by ctor](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#member-type-inference-in-make-by-ctor).
