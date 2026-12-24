# Array counts and traversal

[CoD v0.7.3, Array size and index type](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/libraries/Collections.md#array-size-and-index-type)
and [Array indices in a range](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Iteration.md#array-indices-in-a-range)
govern the registration loop in CommitNotice. The default array axis is
`UInt32`. Even under `default UInt64`, the loop over `0 .. names.size`
must supply an index usable directly at `names[i]`.

The physical header keeps the count in a word. Check a requested count
against the axis before installing the shape. The largest count is the
largest axis value, since the exclusive stop itself must fit. Keep the
separate backing limit. An invalid allocation request raises
`InvalidCapacityError`, an unsuccessful bounded fit yields null and a
static literal needs a representable count at checking.

A size read takes an independent value with the array's index identity
and backing. An ordinal consumer of a branded size in the compiler uses
an explicit conversion. For example, the `len` family in ParserStorage
returns a plain word for both token counts and AST row counts. The
array-length family check recognizes that conversion at the return.
A compact header shares the bounded range's coordinate check. One bare
bound borrows the established builtin type of its peer. A strict brand
requires a written typed bound. Two bare bounds retain their defaults.

## Index types and element representation

[Counts](../workloads/level-2/array-element-loan/Counts.cod) binds
`ref cell = counts[i]` and saves an independent value with
`val saved <- counts[i]`. Writing 9 through the array must change what
cell reads. Writing 41 through cell must change what the array reads.
The saved value stays 17. Changing only the declared index type and
the type of `i` must preserve **9 41 17**.

**Adopted for the seed and booter.** Enforce this separation through
the compiler types. The code choosing element storage or reference
representation must have no access to the array's index type, its
width or brand. Apply the same rule to named, intrinsic, imported and
generic arrays, from construction through traversal and delivery.

* Keep the full array type for declaration identity, method selection,
  schema and count checks. Check an index against its declared domain once.
  Share that decision across declaration checking and emission, including
  indexed reads, writes and case subjects. Evaluate the index once and
  perform the required [bounds check](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/libraries/Collections.md#bounds-and-indexed-destinations)
  before the right operand of a builtin write.
* Give the layout operation only the element type, storage mode and
  applicable backing layout. Pass the checked ordinal to the operation
  computing the displacement. Keep the index type and full array
  descriptor out of both interfaces. The backing pointer width can
  determine a stored edge's width independently of the axis.
* Choose the result from the requested operation, element description,
  access and actual owner. A bits read delivers an independent value.
  A managed loan requires a [typed locator](OwnerRelativeReferences.md#layout-belongs-to-the-selected-target)
  binding the actual owner and offset to the selected element or field
  layout. Preserve the target's access. An [indexed reference binding](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/libraries/Collections.md#indexed-storage-and-traversal)
  selects a slot. If an admitted loan cannot be represented, diagnose
  the use. Never substitute an independent value.

Reuse the booter's [ArrayIndexDomain and ArraySlotElement](../booter/cod/semantics/NativeDeclarations.cod)
and the seed's [IndexedPlace](../seed/lang_seed_bodies.hh). Pass only the
needed fields at the existing selection boundary. A helper that can still
look up the original axis through a syntax row or the full operand table
leaves the same mistake possible. No extra pass or runtime tag is needed.

### Indexed value transfer and reference binding

[Indexed.cod](../workloads/level-2/sum-arguments/Indexed.cod) lends
`rows[coord()]` to `read`. A later argument grows the backing and
writes 59 into the selected row. The program prints **71 73 59** including
the coordinate and argument markers. If that argument only rebinds
`rows` and grows the backing, the reader still sees 41.

**Adopted for the seed, booter and planned production compiler.** Share
the selection used by [readonly indexed arguments](CallEntry.md#readonly-arguments-from-indexed-rows)
below each operation's operand checks. Preserve the selected operation,
nominal type, access, initialization, lifetime and actual owner checks.
A successful loan check alone grants no permission to write or rebind.
Follow CoD v0.8.3 [indexed storage](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/libraries/Collections.md#indexed-storage-and-traversal)
and [destination order](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/libraries/Collections.md#bounds-and-indexed-destinations).

* Capture the array, then evaluate the coordinate once. Check bounds
  against that array's header in its current backing before starting the
  right operand. Use the checked ordinal, data displacement and physical
  stride to select an [inline element or reference slot](OwnerRelativeReferences.md#inline-elements-and-reference-slots).
* For `rows[i] <- value` retain the destination through evaluation and
  cleanup of the input. Preserve the existing snapshot for overlapping
  bits transfers. Resolve the original destination only at the store.
  For a two-row array, save `const ref prior = rows`, select row one, then rebind
  `rows` to `spare` holding 19, grow the backing and supply 59. Reading
  row one through `prior`, `rows` and `spare` must give **59 19 19**.
* For `entries[i] = target` keep the writable slot. Select and check the
  new target independently. Commit its offset only on success. Apply
  the same rule to `rows = spare` and `table.cells = spare` with the
  selected array header as target. A `ref var` formal updates the caller's
  slot. Discarding the result requires no further header or payload read.

For `entries[coord()] = entries[source()]` start with payloads 41 and 17.
Print 71 in `coord` and 73 in `source`, grow in `source` and print the
second payload after catching any bounds failure with marker 81.

| Destination | Source | Expected trace |
| --- | --- | --- |
| 1 | 0 | 71 73 41 |
| 2 | Unreached | 71 81 17 |
| 1 | 2 | 71 73 81 17 |

Keep explicit calls in written argument order. In `([]<-)(rows, value, coord())`
evaluate the value before the coordinate. Sharing the store must
preserve that difference.

**Migration at [b2b40b4](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/booter/cod/object/ModuleLowering.cod#L9196-L9278).**
Reuse the checked array source and row layout. The 36 [selection variants](../workloads/level-2/sum-arguments/README.md#array-selection-through-binding)
without growth or a later write needed no base subtraction. Adding just
the write introduced one in each booter's IR. [Bits replacement](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/booter/cod/object/ModuleLowering.cod#L9997-L10048)
kept a position only for a moving lexical array. The [array rebind](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/booter/cod/object/ModuleLowering.cod#L4181-L4196)
converted the replacement back from an address. The [seed](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_llvm.hh#L7709-L7724)
already retained the inline destination. Both compilers still made
two reverse conversions for `table.cells = spare`. Compare each operation
with its omission in emitted IR, excluding fresh allocation.

### Scalar selections and sum coordinates

The first regression changed only Counts and its coordinate. At 57d8357
the checked booters returned **17 9 17** for a direct loan with UInt8,
UInt32, Axis32 or Axis64. That trace belongs to the independent read.
The seed could lose the same loan across regional growth. The booter
also used different coordinate requirements for case inspection and
assignment of the same sum.

* In the seed, `CheckedArray::slot()` projects the element type and
  storage mode. Retain the regional scalar selection established during
  indexing. Do not consult the operand array type again at receipt.
  Compute displacement from the checked ordinal and element layout.
* In the booter, `require_slot_array_index` completes a literal or
  checks the actual type against the declared domain. Lossless unsigned
  widening applies to a coordinate even if the selected cell is writable.
  A strict brand still requires the matching nominal identity.
* `select_element_use` receives the scalar kind and the requested use.
  A local byte element is a packed one-byte target even in a lexical
  span. Keep the access extent and byte-place evidence together through
  receipt and rebind. Ordinary lexical scalar cells still occupy a word.
  A readonly outbound byte and an independent grouped read retain their
  own conventions.
* The object plan records when a checked scalar selection delivers its
  position. Keep the original array through coordinate evaluation, use
  the header for bounds, then retain its offset plus the checked
  displacement for a direct loan. A copied loan takes the same selection.
  A new selection in a rebindable local leaves earlier copies intact.

[Cells](../workloads/level-2/array-element-loan/Cells.cod) distinguishes
a packed loan from a word access with neighboring bytes. [Rows](../workloads/level-2/array-element-loan/Rows.cod)
uses one domain for inspection and transfer. [Before](../workloads/level-2/array-element-loan/Before.cod)
checks the order of a transfer and its default bounds failure.

**Migration remains open.** Keep the [remaining managed storage work](OwnerRelativeReferences.md#managed-array-storage)
visible, including legacy fixed lexical paths, generic and imported
layouts, references stored in arrays and saved aggregate projections.
A local packed byte cannot be sent under an ordinary lexical word
convention. Retain a located limit until the receiving role accepts
that layout.

## Builtin cursor

[Direct iteration](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Iteration.md#direct-iteration-over-an-iterable)
uses the existing single-source loop header. A range or slice keeps its
selector semantics. For the [builtin array cursor](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/libraries/Collections.md#array-iteration)
retain the original selection once under its actual owner and keep an
ordinal. Resolve the current backing at each read. A bits item takes its
value at that visit. Text borrows remain readonly. The ordinary loop
cleanup targets distinguish a resume at advance from a break at exit.

## Count checks across modules

A generic layout request retains the substituted index beside its
element until planning. Reuse the ordinary index maximum for this
request, a fit and a managed construction. A generic word consumer can
use a widened unsigned count. A branded count needs its explicit
ordinal operation. The vector's backing request uses the same operation
as the comparison with the current count.

The shared image visitor checks the minimum of the axis and physical
limits before multiplying by the stride. The axis is already part of
the completed schema. This changes neither the encoding nor the layout
checksum. The small-axis control uses a numeric brand over UInt8 and a
spare allocation so the larger count still fits the available bytes.

### Reading the image compiler’s command array

The DBMR recipe writer grows a lexical array of C records through a
writable reference. Reading `schema_commands[row].opcode` exposed an
existing fault when the compiler built by the booter emitted Image.
It resolved the header for bounds but passed the row offset directly
to the field read. Both C records and individual bytes have strides
expressed in bytes. Use the checked product kind to resolve the whole
row under its span owner, with the stride as its extent. Keep scalar
loads at their established widths. The NativeRow control isolates this
read from image encoding, including a nonzero row and field.

## Text and current

The declaration walk sees a loop binding before operand checking
establishes the selected item. When the binding supplies a String
construction, require the ordinary operand walk and let its text check
use that same item contract. Keep checking placement and independent
operands in the declaration walk.

## Retained selections

A regional array of product references stores edges of the backing's
chosen width. Read the edge at the visit and bind its target under the
array owner. A later replacement of that slot leaves the current loan
intact. Re-resolve the offset against the current backing for a field
read. A zero edge in a nullable array produces an absent item, including
in the trusted translator where the local absence marker differs from
the graph encoding. Only the ordinal test ends iteration.

The [replay](../workloads/level-2/array-size-iteration/README.md)
covers independent scalar results, static String loans, named regional
arrays of product references and nullable selections. The explicit
Rune cursor and zipped Rune inputs use their ordinary library paths.
These cases leave other text owners, explicit String array cursors,
arbitrary product values and general borrowed elements unproved.

## Authored iteration

The [Notes example](../workloads/level-2/array-size-iteration/Custom.cod)
has its own implementation of the bundled `Iterable[UInt64]` contract.
The expected trace is `10 20 30 0 40 20 30 1 40 20`. Acquisition
prints 10, each test prints 20, and reading and advancing print 30
and 40 respectively. A break on the first visit ends at the first 0.
A function cannot use the procedure cursor even with zero items.

Use the unary header declared in `containers/interfaces`. In the
booter, retain its defining interface row when the package module
publishes its declarations. Use the caller's actual view to find the
application. This lets a renamed or relayed selection work and keeps
an unrelated declaration named Iterable distinct. For String the
application and cursor come from the visible `string` contribution.
The separate Hashable contribution grants no traversal.

Before using the indexed implementation, distinguish absence of an
applicable niladic method from ambiguity or a method beyond current
coverage. The latter two require diagnostics. An unrelated receiver
or a required argument leaves ordinary arrays alone. A procedure on
the named Quantities cursor prints 40 on each advance. Both explicit
and direct visits must give `17 40 17 40`. Using indices instead
silently gave `17 17` at dcaf2db. The trusted translator retains the
applied parent beside the named array and publishes its selected
receiver methods with the type so an import preserves both advances.

The [original comparison](https://github.com/e-wrks/cod-lang/issues/134#issuecomment-7960093696)
separates the conformance, explicit method delivery and loop calls.
A generator can exercise some selections but needs its own generic
frame and has narrower procedure support. Keep the calls in the
source loop's context.

### Delivering the explicit cursor

A separate conformance declaration identifies the applied parent. It
does not add a field to Notes. The trusted seed resolves the unary
application in the defining module and uses ordinary niladic method
entry for the factory and procedure cursor. A whole readonly product
input can supply a view component under its declared owner. The seed
currently admits one UInt64 field, with the same eight-byte extent
under both regional widths and lexical storage. The component uses
the existing two-word loan, also used by text. Read through that loan
when projecting the component. The component slot itself is not Notes.

The trusted manual control reads 0 and 1 after receiving the cursor,
changing count from 1 to 2 through the original target, and rebinding
the source to a different product with count 0. TagManual separately
borrows a named UInt64 array. These establish explicit calls only.

The booter records a local product's unary parent on its declaration
and publishes it through the existing applied conformance payload.
Limit this path to a plain record with no inline parent. Keep the
short scalar method path. A readonly product query with an explicit
owner uses the ordinary owner association and view destination.
For the complete readonly formal the placement supplied at entry is
sufficient. Keep the saved resolution context alongside the target and
use that context when projecting the component. A bits product loan
and a source product loan both supply a target here. Loading the first
word as a scalar would deliver the count in place of the selection.
Subobjects and nullable or opened product owners retain their earlier
requirements.

The manual controls cover mutation of a lexical product and replacement
of a regional binding before growth. Rebinding the lexical product itself
still encounters a writable-place diagnostic in the first booter.

### Checked sites for the four calls

For [direct iteration](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Iteration.md#direct-iteration-over-an-iterable)
the selected Iterable application determines the item before checking
the body. A free function cannot satisfy the request for a member.
Keep one source operand. The result of acquisition is the fresh
cursor and supplies all three later methods.

The seed retains four call expressions per selected traversal. Pass
the checked receiver through ordinary argument preparation, which
uses the recorded argument sources even when no receiver token was
written. Each method retains its own call edge and completion. Use
the supplied regional owner on entry for a whole readonly word
product returning a supported view. Both ends check the parameter.
The earlier raw input lost the backing on a move after returning the
view. The moved saved cursor and replacement during the first visit
both now observe the increased count on the original target.

In the booter reserve a receiver row and four source-located call
rows immediately before each selector header. Use the existing syntax
capacity. The compact two-bound header stays unchanged. Give
each selected call ordinary facts so the call consumers can check
effects and departures separately. Keep the extra sites inert for
bounded selectors and intrinsic visits. Ordinary completion of the
test can take the empty path without invoking current or advance.
Preserve the loop body's original break, continue and outward exits.

A source like `choose(list)` can already have its own arguments and
owner associations. Keep the receiver separate, just as for a written
member call. Copy the successfully evaluated selection once and prepare
the factory input there. Attaching the input owner to the source row
made grouping the source change the outcome. Failure in choose leaves
the factory uncalled.

All four calls inherit the scope, installation prefix, handlers and
cleanup context. The receiver introduces no call. Keep the checked
exits at their respective sites. In the manual spelling a view
binding passes its context to its initializer. Lower the loop through
ordinary invocation and failure propagation, retaining the acquisition
result as the receiver for all three remaining calls. A bare continue
targets advance after cleanup. An empty traversal reaches the optional
else arm via a false test.

### Coverage boundary

This path handles a separate applied declaration for a local Notes
product, visible named array methods and the String view, with an
independent scalar current. General imported product factories,
inline product parents and user-defined cursors delivering borrowed
items remain outside this slice. A String source yielding Rune
also differs from an array of String loans. The explicit `array[String]`
cursor and zipped String arrays remain open. Preserve the existing
direct builtin loan paths and the independent Rune and Quantities
zip controls.
