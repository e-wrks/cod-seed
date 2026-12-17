# Minus zero at an integer destination

Private follow-up to [d5a1747](../overload-literals/README.md) for the [two #77 callers](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7807856599). CoD v0.4.0 [Source § Numeric inference and text literals](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Source.md#numeric-inference-and-text-literals) and [Numeric literals § Dispatch before literal typing](https://github.com/e-wrks/cod-lang/blob/v0.4.0/design/NumericLiterals.md#dispatch-before-literal-typing) require both integer candidates to see the same mathematical zero.

## What the callers observe

[check.py](check.py) changes only the UInt8 parameter in [Base.cod](../overload-literals/Base.cod) to Int64. In [Call.cod](../overload-literals/Call.cod) the typed wrapper prints 71 when the program runs. The second call invokes the selected family as original. Here are the results for that program.

| Argument of original | d5a1747 | Private trial |
| --- | --- | --- |
| 0 | ambiguous | ambiguous |
| -0 | 71 32 | ambiguous |
| -1 | 71 32 | 71 32 |
| -0:UInt64 | range error | 71 71 |
| -0:Int64 | 71 32 | 71 32 |

The same decisions hold with reversed declarations, the unrenamed selection and the varying call moved to the defining module. Grouping the signed literal or sending it to label n keeps the tie. Two calls under different defaults report both ambiguities at 5:15 and 7:15, including the original spelling and Base.cod::route. The declaration commands report incomplete coverage and the provider directory stays empty. Hosting stops at the first error. Applying unary negation in `- 0` or `-(0)` still reaches the separate code 2 limit at 5:24.

[Mark.cod](Mark.cod) fixes the type of a local before calling mark. For 0, -0, -1, -0:Int64, 255 and 256, UInt8 then Int64 defaults now give **8, 8, 64, 64, 8, 64**. Only the second marker changes. Int64 first gives six 64s. Both method orders agree. See [Numeric defaults in source order](https://github.com/e-wrks/cod-lang/blob/v0.4.0/design/NumericLiterals.md#numeric-defaults-in-source-order).

## Where the decision is made

* The first hunk of [compiler.patch](compiler.patch) sends a zero magnitude through the same integer fit test as the spelling 0. The signed lower bounds still apply to negative nonzero magnitudes. Integer bit formation already emitted zero. The checked calls keep the existing unresolved argument, ranking, labels and selected result. The same fit predicate feeds annotations, contextual writes, defaults, arithmetic, integer case patterns, array evidence and generic static array elements.
* The first hunk alone fixed both reported callers. It still left `7:UInt8 + -0` typed Int64, rejected on return to UInt64. With a UInt8 default it returned 7. Name resolution kept ordinary numerals open for a peer but excluded the signed syntax node in that context. The second hunk lets the zero magnitude wait for that peer. The sign remains in the syntax and unresolved operand. No change to precedence, parsing or negative nonzero context rules.
* The checks exercise UInt8, UInt32 and UInt64 returns, annotations, initialization and reassignment, both operand orders, signed boundaries and the UInt64 maximum. UInt8 case and array consumers admit -0 and exclude -1. Both a local and an imported generic array producer return a readable zero. The independent enum membership check still accepts -0 as Zero and rejects -1.
* For the reciprocal sign check, -0.0:Float64 and -0:Float64 give true, 0:Float64 and (-0:Int64):Float64 give false. The last case first fixes the integer value at zero. With an unannotated denominator, `1.0:Float64 / -0 < 0.0:Float64` previously stopped at code 2 and now gives true. See [Group first, then recognize a sign](https://github.com/e-wrks/cod-lang/blob/v0.4.0/design/NumericLiterals.md#group-first-then-recognize-a-sign).

**Coverage limit.** With UInt8 as the only default, the function-local -1 binding fails in all three commands. The module-level -1 binding passes the declaration commands, including provider generation, and fails when hosted. Both placements of -0 now give 0. This comparison leaves that earlier module coverage gap open. The positive-only checks for index capacity and unsigned default expressions and the legacy magnitude-only applicability helper are unchanged. No general inference, ranking or runtime change is claimed.

## Replay

Use the primary checkout with its existing 1259b0c artifacts and pinned Linux x86-64 SDK. Assign `prior` and `trial` two unused private paths. Run the builds serially from the repository root. Each builds a private first stage and compares both generated provider files with the primary build. The prior workload assembles the archived compiler and previous patches. This workload applies the same sequence followed by the two hunks above. No install step is involved.

```bash
ulimit -s 65536
h=workloads/level-3/integer-zero
bash workloads/level-3/overload-literals/build.sh "$prior"
bash "$h/build.sh" "$trial"
tool="$trial/build/bin/cod-booter"
python3 "$h/check.py" "$prior/build/bin/cod-booter" --baseline
python3 "$h/check.py" "$tool"
bash "$h/regressions.sh" "$tool"
size -A "$prior/build/driver.o" "$trial/build/driver.o"
```

Each compiler matched 180 expectations per command for declaration checking, provider generation and hosting, including the expected stops. The two driver objects measured 128,437,071 and 128,437,327 bytes of text respectively on this host. No extra pass, table or change in emitted program representation was needed. This measures compiler size only.

[regressions.sh](regressions.sh) replays the earlier literals, entry targets, fee selection, enum and conversion checks. The original conversion harness allows incomplete coverage status 8 for bad returns only. The private runner also allows it for an ambiguous ordinary method in declaration checking, as observed for the existing bare 7 at 7:15. It preserves every input, the required rejection and diagnostic, and the hosted checks.

The final build repeated the prior 244 literal cases and 149 selection cases per command, including different interpretations, plus the four emitted target comparisons. Ordering retained 18 shared commands, the selected comparison, 21 rejections and provider agreement. The conversion run linked and executed 110 seed programs. The booter matched 110 positive and 96 negative cases in each of its two modes. All runs used the default pointer width.
