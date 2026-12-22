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

## Text and current

The declaration walk sees a loop binding before operand checking
establishes the selected item. When the binding supplies a String
construction, require the ordinary operand walk and let its text check
use that same item contract. Keep checking placement and independent
operands in the declaration walk.

## Implementation in progress

The indexed replay covers compact, grouped and saved ranges, a branded
stop and both CommitNotice registrations. The first booter and trusted
seed exercise a UInt8 count of 255 and reject construction at 256.
The literal String loop and both registration branches run on the
first booter. The seed's direct text loop uses a single-brace body.
The paper's nested scopes and action declarations are separate limits.

An independently authored product declaring an applied Iterable parent
stops at the conformance declaration. A procedure returning a cursor
view also stops independently. Stored links, competing conformances,
explicit cursors and zip require separate checks. No selection of a
user method follows from an indexed read alone.
