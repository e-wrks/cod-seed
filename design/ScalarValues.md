# Scalar context, representation and conversion

Under `default Float32`, a `Float64` price selected by a flag must keep
`16777217.0` and `16777219.0` distinct from their nearest Float32 values.
Converting the already rounded pair to Float64 gives `16777216` and
`16777220`. Both programs can compile and link. Inspect the value the
customer receives.

[CoD v0.7.1 numeric inference and text](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Source.md#numeric-inference-and-text-literals) ·
[Conversions](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#numeric-conversions) ·
[Units](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#units-and-nominal-scalar-domains) ·
[Enum domains](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Source.md#typed-enum-domains)

## Preserve the information each operation needs

1. Keep a numeral's spelling, mathematical value and written-site defaults
   available through grouping and [selection](Selection.md). Recognize a
   literal sign after grouping. Preserve floating negative zero. A caller's
   defaults cannot change a numeral inside an imported definition.
2. Compare bare numerals under each candidate's matching rule. Establish
   the type from the selected parameter or another established context.
   Pass a declared result context through grouping and value-producing arms.
   Apply defaults in written order only where the type remains open. Report
   ambiguity before defaulting. Respect an earlier explicit type or a
   separately computed operand's rounding.
3. After typing, widen only along permitted whole-type lossless paths.
   Preserve units, nominal brands and enum identity through signatures,
   layout and dispatch. A common integer representation confers no permission
   to substitute a mutable target. Keep explicit conversions separate from
   implicit widening and from invoking a named operation on a brand.
4. Evaluate a conversion operand once. Check a typed integer conversion for
   finite, integral, in-range input before an instruction that could discard
   information. Test enum membership before narrowing, including for a
   discarded result. Deliver only on success. In [Advance](../workloads/level-2/ordering-enum/Advance.cod),
   3 succeeds while 4 and 259 must both leave 41 intact. Narrowing 259 to
   one byte first would turn it into 3.

Keep [quantity semantics](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/NamedQuantitiesAndNumericCompatibility.md#implementation-boundary)
in the checked operation. Native arithmetic can use the chosen numerical
representation once the unit, method and adaptation are established.
Specialization must preserve the same choices and failures.

Preserve enum aliases in source reports and compare their represented cases
for coverage. A guard that can fail leaves its case uncovered. For text,
preserve the distinction between a UTF-8 byte sequence, a Unicode scalar and
a static array of Runes. A [Rune conversion](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#rune-scalar-values)
reads one scalar, including an embedded zero. Avoid using host string length
or character width as a substitute for the declared extent.

## Implementation and limits

Trace [seed scalar operations](../seed/lang_scalar_operations.hh) and
[body translation](../seed/lang_seed_bodies.hh) against the booter's
[operand checking](../booter/cod/semantics/OperandChecking.cod) and
[object lowering](../booter/cod/object/ModuleLowering.cod). Compare
[explicit conversions](../workloads/level-2/explicit-conversions/),
[ordering cases](../workloads/level-2/ordering-enum/),
[brands](../workloads/level-2/nominal-brands/) and
[Rune results](../workloads/level-2/rune-result/).

[Open call operands](https://github.com/e-wrks/cod-seed/commit/37823850fb7cec95160dee28780e5ee91adca0e6) and [bare function tails](https://github.com/e-wrks/cod-seed/commit/a54d6a8a831466e9a3ab36a18f2820f9a107114f)
cover different consumers. At [3860d6e](https://github.com/e-wrks/cod-seed/blob/3860d6eab9ebbe3239fb8dfa6030a4f3e19103da/booter/cod/semantics/NameResolution.cod#L5634-L5657)
the price example with separate explicit returns worked in both compilers.
For `return case flag of { true -> 16777217.0; false -> 16777219.0 }`
only the booters preserved both values. A bare case tail or value-producing
`if` rounded early in both compilers. Compare the
[seed case context](https://github.com/e-wrks/cod-seed/blob/3860d6eab9ebbe3239fb8dfa6030a4f3e19103da/seed/lang_seed_bodies.hh#L13425-L13426)
with the [booter tail context](https://github.com/e-wrks/cod-seed/blob/3860d6eab9ebbe3239fb8dfa6030a4f3e19103da/booter/cod/semantics/NameResolution.cod#L9653-L9662).
An independently inferred Float32 local should retain that rounding.

[Fixed-width fractions](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/FixedWidthFractions.md) remain deferred.
Preserve the `//` reservation, `#` comments and representation-independent
units. Revisit literal admission, promotion, layout, loans, transfer and
formatting together when a fraction implementation is in scope.
