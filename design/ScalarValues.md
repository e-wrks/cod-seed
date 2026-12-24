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

For text, distinguish a UTF-8 byte sequence, a Unicode scalar and a static
array of Runes. A [Rune conversion](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#rune-scalar-values)
reads one scalar, including an embedded zero. Avoid using host string length
or character width as a substitute for the declared extent.

## Checking enum cases

In [the delivery example](../workloads/level-1/enum-case.cod), the
`LegacyReady` guard writes `Pending` through the borrowed `state` and
returns false. The next arm must see `Pending`. The program prints
**22 11**. Change just the subject in `live_priority` to `(state)` and
the scan keeps its initial value, giving **22 22**.
Under [CoD v0.8.2 case control](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Source.md#case-heads-and-control),
evaluate the subject once and scan the arms in source order.

**Check every enum case in the ordinary operand visit, once the subject
has a type.** After sum preparation, use the existing
[body demand](../booter/cod/semantics/DeclarationDemand.cod) for an enum
case or a named member whose domain is still pending. Declaration and
provider checks need the enclosing body even if nobody calls it.
Bitcode, object and hosted commands consume the same decision.
Keep established Boolean checks and sum receipts intact. Report an
unknown member at its pattern and a non-Boolean guard at the guard.

* Resolve patterns in the [selected enum domain](ModuleWorlds.md#selecting-an-enum-domain).
  Keep the written spelling and site for diagnostics. Within that domain
  compare canonical codes and count distinct values. In `Tone`, `Soft`
  and `Quiet` both denote 1. Covering both still leaves `Loud` uncovered.
  Equal codes in distinct nominal types confer no compatibility.
* Keep reception, access, presence and actual owner on the checked
  subject. Preserve the selected place throughout a borrowed scan.
  A guard that can decline or an arm that always falls through cannot
  establish coverage on its own. When the scan resumes after a possible
  write to the place, invalidate earlier exclusions using the existing
  flow checks. A grouped value keeps its snapshot. Track possible
  absence separately from the member count.
* Pass the checked member codes and control decisions to lowering.
  The trusted seed preserves the same distinction between a live
  place and a value. The booter owns the static coverage check.

Reuse the checked enum assertion for both `1:Tone` and `(1):Tone`,
including membership before narrowing.
For `val t <- try { Quiet:Tone } finally { {} }`, the ordinary result
check supplies the type of `t`. The same applies to a `case` result
or an independently checked full scope. Early type tracing need not
repeat branch inference or coverage analysis.

At [c74b57f](https://github.com/e-wrks/cod-seed/blob/c74b57fcb2047cc5fd0b3a9b357e638bac75a2e9/booter/cod/semantics/DeclarationTypes.cod#L1313-L1352),
both booters rejected the `try` example followed by the `Tone` case
in declaration and provider checks. Hosted execution gave **41** beside
the declaration and stopped at the pattern with either selection.
The direct literal `1:Tone` also lost its type during early checking.

[Borrowed enum controls](../workloads/level-2/ordering-enum/README.md#borrowed-subjects-and-enum-domains)
exercise both selection routes and the declaration beside the caller.
[Declaration types](../booter/cod/semantics/DeclarationTypes.cod) requests
the enclosing body and projects the selected domain once the operand
has a type. [Operand checking](../booter/cod/semantics/OperandChecking.cod)
uses the pattern site for exclusion within the current scan generation.
The signed guard and grouped twin exercise the subsequent read.

## Declared result context in branches

In [Missing.cod](../workloads/level-2/tail-transfer/Missing.cod), add
`default Float32` before the imports and replace the declaration of `price`.

```cod
func price(flag:bool) -> Float64 {
    if (flag) { 16777217.0 } else { 16777219.0 }
}
```

The calls in true, false order must print **16777217 16777219**.
The declared destination gives both decimals their type under
[CoD v0.8.2 literal typing](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Source.md#numeric-inference-and-text-literals).
The same holds for an explicit `return` of the choice, a `case` with
these two tails or a `try` delivering one price from its body and the
other from a matching handler.

**Pass an established scalar value context along the existing
[result-use edges](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/OperandChecking.cod#L41818-L41936)
in the booter and through the seed's [result context](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/seed/lang_seed_bodies.hh#L8661-L8676).**
Follow parentheses, the last item of a group, each contributing arm
and a value break to its own case. The context reaches a bare numeral
before defaulting. Guards, earlier statements and a normal `finally`
body have their own uses. A return inside cleanup follows its own
destination.

An explicit `:Float32`, a previously inferred Float32 local or an
independently inferred `{{ ... }}` rounds first. Preserve the rounded
pair **16777216 16777220** there. Keep the types of intermediate arithmetic
and selected callees. Apply [ordinary result checks](Results.md#joining-scalar-branch-results)
to already typed values.

**Observed at b525492.** The trusted seed and both booters printed the
rounded pair for all three bare branch tails. Separate explicit returns
preserved both prices. Only the booters handled `return case` correctly.
Their [case context](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/NameResolution.cod#L5716-L5723)
reaches the arm tails, while [implicit return](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/NameResolution.cod#L9795-L9805)
marks only an immediate numeral. The emitted code widened already
rounded Float32 values. Check the prepared value with a deferred
`if returning (val n)` that returns 71 for 16777217, 73 for 16777219
and 99 otherwise. It gave **99 99** for the branch tails and **71 73**
for separate explicit returns. Correct this loss before admitting more
mixed numeric results.

**Bootstrap coverage.** [The price replay](../workloads/level-2/tail-transfer/README.md#declared-scalar-branch-results)
compares selected literals, already rounded values, the typed alternatives
and a deferred observer. [Name resolution](../booter/cod/semantics/NameResolution.cod)
marks the declared or annotated destination once. The reverse result-use
traversal in [operand checking](../booter/cod/semantics/OperandChecking.cod)
carries it to the contributing tails, including a value break addressed
to its own case. [Seed extraction](../seed/lang_seed_bodies.hh) keeps
the numeric type on suspended arm and group work. In particular an inner
ordinary group resumes with that context. A full scope still infers
its own result. The seed continues to require payload-free case breaks.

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
