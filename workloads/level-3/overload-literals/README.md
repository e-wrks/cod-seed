# Overload selection before integer defaulting

In [Base.cod](Base.cod) the UInt64 method returns 71 and the UInt8 method returns 32. [Call.cod](Call.cod) first calls the defining module's wrapper with its typed input, then calls the same family as `original`. Append [second.inc](second.inc) to change the active numeric default in that client and repeat the call. The two bare 1s must each be ambiguous.

This is the private follow-up to [71c9984](../overload-selection/README.md) for [the #77 review](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7806872424). The rules are CoD v0.4.0 [Source § Numeric inference and text literals](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Source.md#numeric-inference-and-text-literals) and [Numeric literals § Dispatch before literal typing](https://github.com/e-wrks/cod-lang/blob/v0.4.0/design/NumericLiterals.md#dispatch-before-literal-typing). The archived compiler source retains the original directive syntax.

| Input to the two client calls | Observed at 71c9984 | Required in this trial |
| --- | --- | --- |
| Bare 1 or 0 | 71 32 71 | Ambiguous at 5:15 and 7:15 |
| Same, exchanging only the client directives | 71 71 32 | Both still ambiguous |
| Bare 256 under UInt8 then UInt64 | First numeral rejected | 71 71 71 |
| Each 1 bound to its own local before the call | 71 32 71 | 71 32 71 |
| Explicit UInt64 then UInt8 inputs | 71 71 32 | 71 71 32 |

## Replay

From the primary checkout, assign `prior` and `trial` two unused private paths. The scripts assemble the pinned sources and patches, build serially with the pinned Linux x86-64 SDK, compare the generated provider files and link private first stages against the existing 1259b0c artifacts. There is no installation step.

```bash
ulimit -s 65536
h=workloads/level-3/overload-literals
f=workloads/level-3/overload-selection
d=workloads/level-3/explicit-call-admission
s=workloads/level-3/scoped-unification
bash "$f/build.sh" "$prior"
bash "$h/build.sh" "$trial"
tool="$trial/build/bin/cod-booter"
python3 "$h/check.py" "$prior/build/bin/cod-booter" --baseline
python3 "$h/check.py" "$tool"
python3 "$h/entries.py" "$tool"
size -A "$prior/build/driver.o" "$trial/build/driver.o"
python3 "$f/check.py" "$tool"
bash "$f/moves.sh" "$tool"
python3 "$f/cost.py" "$trial"
python3 "$d/check.py" "$tool"
bash "$d/clauses.sh" "$tool" "$trial/build/bin/cod-seed"
python3 "$s/check.py" "$tool"
bash "$s/moves.sh" "$tool"
bash workloads/level-2/argument-defaults/loans.sh "$tool"
bash workloads/level-2/diagnostics/check.sh "$tool"
```

[check.py](check.py) writes the variants in a temporary directory. Every case exercises declaration checking, C provider generation and hosting. An invalid program must leave its provider directory empty. The verified replay matched 20 baseline and 244 trial cases per command. The baseline mode deliberately requires the prior incorrect outcomes. The prior clause script retains its existing WrongInput status adjustment.

## Following the written input

* **Before checking operands.** Local name resolution already marked bare integers in ordinary argument position. The published fixed single-signature and ordinary family routes also preserved that context. The compact family selected through `prepare_named_value_use` bound the call without doing so. The consumer then saw a completed UInt8 or UInt64, or a defaulting failure, before it could compare the candidates. The first trial shared actual preparation at `bind_named_value_call`. That alone restored the positional ambiguity and 256. A standalone binding still completes its own type first.
* **Public labels.** That first trial still rejected the imported `1:UInt64 -> n` during declaration preparation. The early label gate now admits the compact family. The public row keeps its original method identity and the formal's spelling. The defining use reads the same parameter name from the binding. Labels filter the effective methods after override masking. Methods with distinct labels small and large can therefore be selected even when both types fit the numeral.
* **Comparison and execution.** The [patch](compiler.patch) leaves `rank_scalar`, `better_projection` and `unique_method` unchanged. Fit is tested on the mathematical integer while a fitting literal remains neutral. Only the winner supplies a type. The compact unary send records the underlying operand for lowering. It needs no permutation or default steps. The echo variant returns the actual 256, 257 and 255. [entries.py](entries.py) uses the typed program to identify the two emitted entries and checks direct call targets for grouped, labeled and independently bound inputs. In these objects the wrapper and both 256 calls reached cod.proc.16. The separate UInt8 binding reached cod.proc.30. These numbers identify entries only within these builds.
* **Independent diagnostics.** The diagnostic retains the spelling original and the canonical Base.cod::route through a second rename. The checker can advance past a rejected module expression or a symbolic call whose sole input is the failed expression. It checks the syntax boundary, records outstanding checks and resumes at the next module item. An additional bad return is visible at 8:33. Caps one and two preserve the corresponding prefix. This recovery supplies no value or effect. A rejected initializer with a dependent binding remains a terminal case. Hosting can stop at the first ambiguity.

## Extension and override

The Boolean sibling leaves one numeric candidate in the source interpretation. In the receiving interpretation, adding a UInt8 method makes bare 1 ambiguous, typed UInt8 selects 41, and 256 still gives 71. Overriding UInt64 instead gives 41 even for bare 1. The source still gives 71 before and after the call. The inherited Boolean method selected by flag gives 32. The driver reverses the directives selecting the two families and checks the extending module's own calls separately.

Two distinct problems surfaced while publishing that family.

1. Initially a copied label's existing graph offsets were compared with the length of the receiving file. Padding that file could change the result. Validation and publication now agree on the interval's owner. Copied spellings stay in the graph table.
2. The unmodified baseline already rejected a re-exported extension with one new method in both declaration commands, while hosting printed 41 and 71. An unrelated borrowed formal changed the storage estimate and made those checks pass. The compiler attempted a second ordinary signature for a family already staged. Skipping that duplicate fixed the short module. Adding an unused scalar function still exposed a shortage. The sparse declaration estimate counted the local declarations and formals but omitted the inherited entries. The final reservation also covers those entries before any override masking, leaving room for later declarations.

## Costs and scope

The compact unary comparison keeps its three arrays. The previous [cost check](../overload-selection/cost.py) reads the generated LLVM and verifies 40, 1 and 1 byte strides with three 16-byte headers. Two methods request 132 bytes together. The parameter spellings reuse existing row fields and need space in the compiler's spelling table. The sparse declaration reservation now includes an upper bound of one extra slot per inherited method before masking overrides. The emitted `reserve_interfaces` stride is 424 bytes per slot on this build. Actual growth depends on the available capacity. The private compiler driver object grew from 128,340,559 to 128,437,071 bytes of text. This is a size comparison only.

The trial concerns the fixed scalar profile exercised here. The result does not extend floating inference, general non-scalar overloads, knowhow specificity, structural actions or the newer directive spelling. The earlier three-owner comparison bound and singleton extension intake limit remain separate. The public installation and libraries are unchanged.
