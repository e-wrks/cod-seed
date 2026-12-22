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

## Authored iteration remains open

The direct array loop can only implement the builtin cursor. At the
header the booter checks local and imported receiver methods for an
applicable niladic `.iter()`. Retain the ordinary receiver identity
and visibility tests. An unrelated method or one requiring an input
does not supply that call. Report ambiguity or a located profile limit
when the indexed implementation would bypass an authored method.
For example, a procedure on the Quantities cursor prints 40 on each
advance. Explicit iteration yields `17 40 17 40`. Direct traversal at
dcaf2db silently printed `17 17`.

The [Notes example](../workloads/level-2/array-size-iteration/Custom.cod)
needs a nominal application of the published Iterable head to UInt64.
Its expected trace is `10 20 30 0 40 20 30 1 40 20`. The first 10 is
acquisition, each 20 tests availability, and 30 and 40 read and
advance. A break on the first visit ends at the first 0. A function
cannot use this procedure cursor even when the count is zero.

Three boundaries determine the remaining implementation cost.

1. A fixed product with an applied parent stops at the declaration
   even after removing all methods and the loop. Extend
   `resolve_conformance` and trusted declaration translation, carry
   the applied contract across module interfaces and select the one
   visible canonical Iterable application, including through aliases.
   Preserve missing, ambiguous and unsupported evidence separately.
2. A manual call to an explicit-owner product factory returning a view
   stops independently. The booter's `prepare_record_read` supports a
   limited scalar function path. A free factory returning a cursor over
   a borrowed Tags array runs with the ordinary cursor calls. Use
   ordinary owner binding and fresh result delivery for the member.
   The trusted seed also needs the corresponding product borrow in its
   supported view layouts and procedure member entry.
3. Each source loop needs four checked call sites with the selected
   signatures, receiver access, effects, departures and cleanup. The
   acquisition result stays live for the loop. Reuse the existing
   advance and exit targets. A generic generator can exercise some
   selections today, but `read_body_member` restricts procedure results
   and incoming symbols, and `lower_generic_member` requires a
   `GenericFrame`. A source loop must keep its actual call context.

These changes span both compilers and ordinary method delivery as well
as loop checking and lowering. The current replay cannot establish
general [Iterable traversal](https://github.com/e-wrks/cod-lang/issues/134#issuecomment-7960093696).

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

In the booter reserve four source-located rows immediately before each
selector header. Keep the compact two-bound header unchanged. Give
each selected call ordinary facts so the call consumers can check
effects and departures separately. Keep the extra sites inert for
bounded selectors and intrinsic visits. Ordinary completion of the
test can take the empty path without invoking current or advance.
Preserve the loop body's original break, continue and outward exits.
