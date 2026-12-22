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

## Implementation in progress

The first indexed replay covers compact, grouped and saved ranges, a
branded stop and both CommitNotice registrations. The first booter and trusted seed both exercise a UInt8 count of 255 and reject construction at 256. The first booter runs the literal String loop and both registration branches. Raw layout,
image validation and traversal are under verification. Independent
nominal Iterable evidence, stored links, explicit cursors and zip require
separate checks. A selected indexed read alone proves none of those routes.
