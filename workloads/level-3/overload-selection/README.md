# One fee family in one program

[Fees.cod](Fees.cod) defines the amount calculation once. Its wrapper calls `fee` on loans to 17 in red and 31 in blue. [Run.cod](Run.cod) calls that wrapper and selects the very same family as `charge` via `using`. It sends the same loans with b first. Each call gives **1731**. The last call really enters the unary overload and reads **17**.

This is a private compiler comparison for [#77](https://github.com/e-wrks/cod-lang/issues/77). It follows [one selection rule at ba6f5ca](https://github.com/e-wrks/cod-lang/blob/ba6f5caae9711b5037c7ac9bf33e5e868a89ca51/design/ParameterUnification.md#one-selection-rule-in-the-module-world), [#74 on changes to the effective family](https://github.com/e-wrks/cod-lang/blob/389e28777c8d77489d5b43e20c782ddf5850d0ee/design/CapabilitySelection.md#which-changes-can-affect-the-choice), v0.4.0 [Calls § Argument binding and defaults and § Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#argument-binding-and-defaults), [Modules § Public selectors](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Modules.md#public-selectors) and the working [declaration and call clauses](https://github.com/e-wrks/cod-lang/blob/ba6f5caae9711b5037c7ac9bf33e5e868a89ca51/spec/Calls.md#declaration-and-call-clauses).

The [31922d9 driver](../explicit-call-admission/check.py) also compares another fixture. Its `place(..., local=True)` removes export and pastes a new definition named charge into the client. The two programs check the same arithmetic and inputs, with different declaration identities. Here both uses occur together. The [movement test](moves.sh) duplicates only the caller and its preparation helpers. Both reach one declaration of each fee method.

## Replay

Run at the repository root on Linux x86-64 using the pinned SDK and the 1259b0c installation. Give `prior` and `trial` fresh private paths. Build serially. Each build assembles the earlier patches from the archived source, translates the compiler with its private seed, compares both generated C provider files and links the private first stage against the same runtime. The resulting compilers stay outside the installation.

```bash
ulimit -s 65536
h=workloads/level-3/overload-selection
d=workloads/level-3/explicit-call-admission
s=workloads/level-3/scoped-unification
bash "$d/build.sh" "$prior"
bash "$h/build.sh" "$trial"
tool="$trial/build/bin/cod-booter"
before="$prior/build/bin/cod-booter"
python3 "$h/check.py" "$before" --baseline
python3 "$h/check.py" "$tool"
bash "$h/moves.sh" "$tool"
python3 "$h/cost.py" "$trial"
bash "$d/objects.sh" "$tool" "$before"
size -A "$prior/build/driver.o" "$trial/build/driver.o"
python3 "$d/check.py" "$tool"
bash "$d/clauses.sh" "$tool" "$trial/build/bin/cod-seed"
python3 "$s/check.py" "$tool"
bash "$s/moves.sh" "$tool"
bash workloads/level-2/argument-defaults/loans.sh "$tool"
bash workloads/level-2/diagnostics/check.sh "$tool"
```

[check.py](check.py) matched 34 baseline cases and 149 trial cases per command, including expected rejections. The commands were declaration checking, provider generation and hosting. The previous admission suite matched 228 cases per command and two independent diagnostic walks. The prior singleton object comparison also kept its 3,799-byte text section. The call-clause replay uses the earlier [WrongInput adjustment](../explicit-call-admission/clauses.diff). No change to its Tie expectation was needed.

## What changed the decision

On 31922d9, a unary `ref flat:UInt64 in Q` with `const owner Q` was enough to change the route for an unrelated three-input call. With a labeled defining use the compiler reported unsupported default preparation at Fees.cod 9:12. With both uses positional and explicit it reached an unconsumed clause at Run.cod 10:57. Making just the target readonly removed these stops. The compiler had classified disjoint arities as a dispatch strategy. One reader bypassed projection and the other failed to consume the clause. The unary formal's access still has to be checked when that method is actually called.

The [private patch](compiler.patch) stages a table at a call. Storing another copy of each normalized declaration at publication would still require separate projections of labels, defaults and owner substitutions at every use. Comparing the two representations through accessors at every ranking step would repeat those projections. The table pays for scratch and signature reads, and keeps the decisions local to the particular interpretation and actuals.

| Step | Producer and consumer in the staged compiler |
| --- | --- |
| Establish the family | `check_fixed_value_families` collects fixed signatures before body demand. Disjoint fixed shapes outside that collector can defer completion. The local bit tracks that declaration path. The interface no longer publishes a flag to dispatch by arity. Both shortcuts that returned a method by arity alone are gone. |
| Read the call | `check_direct_call` and `check_imported_value_call` read the effective chain or interface range. `ordinary_inputs` distinguishes the operand protocol. `select_projection` counts plausible widths, allowing omissions where defaults are possible. Packs use separate expansion. An omitted argument still needs a declared default in its own slot. Only the plausible shapes need input and rank storage. |
| Admit a method | `project_signature` reads local bindings or public rows. `project_written` binds each send to the candidate's own parameter, checks missing, duplicate and unknown labels and counts defaults. `explicit_projection` checks the public owner slots against that map. For competing shapes `admit_inputs` uses private role equations and `rank_scalar` checks each written value. The selected signature must still prove access, placement, authority and argument conversions. |
| Compare | `better_projection` compares typed conversions in written order. A fitting untyped integer is neutral. A gain on one input cannot erase a loss on another. Fewer defaults breaks a tie only after ordinary specificity. `unique_method` checks that the provisional best dominates every other survivor. `check_named_value_call` applies override masking to the compact named scalar rows and shares the scalar check and winner comparison. |
| Prepare and emit | Only the winner retains a send. `retain_projection` records each written operand with its original parameter and receiving steps in formal order. Positional identity sends keep their existing links. The defining call commits explicit owner bindings and records the definition. The alias records the selected interface and its entry, failure and completion facts. The final clause-use guard remains. `ModuleLowering` reads the retained target and mapping without selecting again. |
| Report rejection | A failed call has no executable winner. The compiler can retain the family, written call site and issue. The diagnostic for a rejected alias identifies charge and the defining path ending in Fees.cod::fee, including through a re-export. An invalid use followed by an independent bad return reports both in checking and provider mode, with incomplete coverage and no output. |

Two intermediate attempts exposed additional obligations. Ranking every formal even with only one feasible shape rejected pcl's six-input `take_byte_run` at ByteStream.cod 115:10. Checking the sole shape through its actual signature preserves the function and product checks without inventing scalar ranks. A labeled bare `1 -> tier` also defaulted early in the defining caller. Name resolution now keeps the actual numeral open through its label, using the same integer context producer as the published call. Negative inputs retain their sign.

## Discriminators

* The 32 paired programs vary both send orders independently, inference versus explicit owners, both unary target permissions and both declaration orders. A readonly target fails the writable unary demand. Incorrect owner slots, duplicate bindings, extra clauses and invalid ordinary labels are isolated to one use at a time.
* With 17 and 43 in one owner, the exact UInt8 tier gives **60**. Specifying U leaves **1743**. A subsequent inferred call gives **60** again. A bare 1 ties without the clause. Ambiguity stays terminal. An intermediate variant sent that finding through comparison recovery and incorrectly changed the existing Tie control to status 8. A bare 256 cannot select UInt8. A signed −1 reaches the negative branch.
* [Conflict.cod](../../level-2/argument-defaults/Conflict.cod) gives crossing conversions. Both orders remain ambiguous. Renaming the second method's parameters to b then a aligns the conversions for labeled sends. Fewer defaults then selects **708** in either written order. The positional call still ties. A more specific method needing a default can win outright.
* A fourth distinct formal owner exceeds the existing three-equation scratch even with only two actual owners. The potentially applicable candidate yields a located limit in either order. A Boolean tier proves it inapplicable and allows the surviving **17**. The limit cannot silently pick a method.
* The visible unary procedure can need @rate even when the call uses three inputs. Either caller alone needs a supply. Installing 59 gives **1731** at both sites, or **1759** with the read in the selected method.
* [Extended.cod](Extended.cod) uses `import` to add an exact UInt8 method to [Base](Base.cod). In [one program](Extension.cod) the enriched call gives **41** and the original still widens to UInt64 for **71**, in either execution order. A matching UInt64 override is also confined to the receiving interpretation. Replacing the extension's import with using rejects at its declaration. The interpretation matters even when the base identity agrees.
* [move.inc](move.inc) demands mark then advance exactly once. The second argument moves the owner and writes 41 through the first target before returning the loan to 31. The bound result is **3141** through both spellings at regional widths 32 and 64. The linked observer counts four forced moves in total.

## Cost and limits

[cost.py](cost.py) reads the generated LLVM allocation expressions. For C effective candidates and W formal positions across plausible shapes, the three temporary extents request **48 + 40C + 73W bytes** on this build. Each array has a 16-byte header. The two-method example requires 347 bytes for the three-input call and 201 for the unary call. Two three-input methods require 566. For a candidate with three parameters the explicit owner comparison requests another 160 bytes, a 16-byte header and three 48-byte slots. The local binding commit still sizes its own slots by syntax span. The compact named extension uses 48 + 42C bytes. A retained send uses 24 bytes per parameter plus the growable array header and spare capacity. These are requested array sizes. They exclude scalar temporaries, allocator overhead, default expression steps and other compiler state.

The object observer finds two direct calls to the same amount entry (cod.proc.32) and a separate unary entry (cod.proc.50). The method numbers describe these objects only. Each object has 5,335 bytes of text. The inferred and explicit caller text sections match byte for byte for each order after padding omitted source clauses. The private compiler driver object grew from 128,279,807 to 128,340,559 bytes of text at the same build settings. These sizes establish no speedup.

Ordinary singleton positional calls can check their signature directly. A unique feasible shape still checks labels, public owner arguments and the selected signature. Some protocols retain specialized applicability, including pack expansion, mirrored and runtime selectors, non-scalar competing forms, action and generic contracts, and implicit receivers. In particular `select_value_candidates` and `select_imported_value` still serve those other representations. This trial establishes the shared algorithm for the exercised fixed scalar and UInt64 loan profile and the compact named scalar comparison. It does not generalize knowhow specificity, structural invocation, or extension intake to arbitrary signatures. The extension fixture uses a published family with two base methods. Reducing that producer to a single exported method stopped at the extending declaration, Extended.cod 2:1 code 11, on the baseline and trial. The [four-slot boundary](../explicit-call-admission/README.md#two-operands-and-four-public-slots) and [earlier clause replay adjustment](../explicit-call-admission/clauses.diff) remain separate.
