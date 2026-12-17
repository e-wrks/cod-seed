# Scoped owner matching

Private comparison from [67d54f2](../action-invocation-and-dispatch) for [cod-lang #77](https://github.com/e-wrks/cod-lang/issues/77). The design input is [Parameter unification at 95f67e2](https://github.com/e-wrks/cod-lang/blob/95f67e2d8f3d08210c81fce4fe796a06f689d92d/design/ParameterUnification.md). See v0.4.0 [Calls § Argument binding and defaults](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#argument-binding-and-defaults), [Storage § Owner-qualified construction](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#owner-qualified-construction) and working [Calls § Declaration and call clauses](https://github.com/e-wrks/cod-lang/blob/95f67e2d8f3d08210c81fce4fe796a06f689d92d/spec/Calls.md#declaration-and-call-clauses). Action syntax and matching here are provisional.

## Replay

Use the primary root, its pinned SDK and installed 1259b0c artifacts. Supply a new private directory in the agreed build lane. Run one build at a time. The script stages sources and compares generated provider C and header before linking the private booter. It does not install anything.

```bash
ulimit -s 65536
d=workloads/level-3/scoped-unification
bash "$d/build.sh" "$trial"
tool="$trial/build/bin/cod-booter"
python3 "$d/check.py" "$tool"
bash "$d/moves.sh" "$tool"
bash workloads/level-2/argument-defaults/loans.sh "$tool"
# Optional comparison in a second fresh directory, after the first build
bash "$d/../action-invocation-and-dispatch/build.sh" "$prior"
python3 "$d/cost.py" "$prior/build/bin/cod-booter" "$tool"
```

The verified run covered 139 cases each in declaration checking, C provider generation and hosted execution, including intended rejections. The linked movement controls recorded 4 + 4 + 1 large moves. The existing loan suite passed independently.

## Which method runs?

[Fees](Fees.cod) has two methods. At an annotated UInt8 tier the method returning a sum has the better conversion, provided both inputs have the same owner. Otherwise the independent-owner method combines the digits. [Audit](Audit.cod) therefore prints 1731, 60, 3143. The split first call rules out the narrow method after a first successful equation. The middle call needs that method again. The last call reverses the assignment of the two actual owners. Both orders of declaration, local and renamed import, both starting calls and a changed body agree. A bare tier still ties on shared inputs. Removing the tier from both declarations hits the existing duplicate-signature diagnostic. This experiment makes no new rule for ranking by owner repetition alone.

With both inputs from red, `charge(y -> b,x -> a,1:UInt8 -> tier) where [red -> L,red -> U]` must return 1743. The otherwise better method lacks L and U. At 235346b the renamed call succeeded and the local call failed with code 9. The final comparison checks the public owner slots against each candidate's own argument projection before ranking. It uses the same local binder reader as positional calls. Published readonly word-loan anchors carry an ordinal and interned label range in the existing interface payload. Neither a parameter name nor a caller's local syntax position identifies a foreign role.

[Move](Move.cod) uses the same signatures. The drivers change the bodies to 100a + b for shared inputs and 10a + b for the other method. Preparing a grows the region, changes b's original 17 to 41 and returns the target containing 31. The shared case gives 3141. A different b in another store contains 19, giving 329 through the second method. Removing that method rejects the split call. Early trials passed the static checks but lost the selected target when the region moved. An intermediate change retained the locator while losing the role's incoming controller at fact reset. The final path keeps both. The linked observer forces movement during preparation at both actual owner widths and during the reader's second step.

## Public correspondence

[Both](Both.cod) calls [Infer](Infer.cod) with one store and two stores. The driver stages the [existing vocabulary and implementations](../../level-2/knowhow) and varies the facade. ParcelOrder declares S then T. Aliased declares T then S. Both implement a public L then R, with L going to the parcel's S and R to the limit's T. Keep the existing operation proof through the selected requirement. Check the explicit clause against its public recipe after operand facts have been initialized. A marker retained before initialization was silently reset and left valid clauses at the generic profile gate.

Inference, `where [U,V]` and `where [V -> R,U -> L]` each yield 41,42,43 twice, in either call order. The clauses swapping the actuals or repeating U disagree with the generic declaration even if the first call shares one owner. Private S,T and the caller's U,V are unavailable as labels. SameOwner fails at its implementation even without a use. This extra clause check covers imported, readonly owner requirements called with positional direct formals. It does not generalize clause checking to arbitrary nested generic expressions.

## The scoped reader

[Third](Third.cod) constructs one receiver before either session. The third call combines source 2 with session and tree 1. Its offsets are [1,2). Both earlier offsets remain [0,1). The first live root now ends at 2, the second at 1. Writing 71 into source 2 and 43 into root 2 reaches exactly those loans. [After](After.cod) closes each P before observing the surviving source and tree. The public binder list controls position and labels. Input use supplies the correspondence to private declarations. A stale explicit P and an independent later return mismatch report codes 6 and 10 in order, with incomplete coverage and no provider. Hosting can stop at the first error.

[Pipeline](Pipeline.cod) calls two actions in ordinary source order. The first allocates a copy in N. The second reads it through a readonly reference in N. Its invocation promises an allocation-capable Nodes role via a separate fixed binding to a writable target. A nonallocating implementation suffices. The call still needs the public authority and a qualifying input. Removing the anchor or weakening the caller fails. Weakening both the promise and caller succeeds. Changing which action allocates also gives 43. A readonly promise cannot conceal that allocation. The [movement edit](inspect.diff) grows N before the read. An outer fixed G, collapsed private P and N, or exchanged result owners fail even when actuals coincide. Sharing S and P grants no allocation through S.

| Comparison | Aligned readonly consumer under writable promise | Same consumer with private N before S |
| --- | --- | --- |
| 67d54f2 exact permissions | Reject at binding | Reject at binding |
| Intermediate directional comparison by private ordinal | 43 | Reject at binding |
| Input correspondence with directional checks | 43 | 43 |

The middle row was a development observation. The final suite retains both inputs. For the aligned case move `const owner N` to the end of Inspect's clause. With the public role also readonly the exact control succeeds. At 67d54f2 Third and After already gave 43 through their explicit local actions, while both ordinary overload sets stopped on the declarations and the explicit requirement stopped in the relay.

### Scope and cost

The shared part compares resolved roles, using one table per candidate or comparison. Repeating a key checks the earlier value. For an implementation proof the mapping is also injective, so two independent public roles cannot collapse into one private role. Actual calls may instantiate them with the same owner. Access and permissions are directional checks on those roles. Lifetime, effect and transfer checks remain with their ordinary consumers. Only selected calls prepare operands. A failure record helps the existing recovery walker skip the rejected call without manufacturing a result.

The bounded table holds three pairs of UInt64. The private seed's IR for `value_applicability` shows six inline words (48 bytes). The 235346b array variant requested a 64-byte lexical extent per entry to that function, including calls without loans. The trial keeps a linear lookup and avoids that allocation. There is no new runtime owner search. Explicit binder slots and argument projections still have compiler-side costs. The bound limits this implementation. A fourth role is outside this comparison.

Coverage is a local single-view action input, represented result shapes and readonly UInt64 loans in the ordinary overload trial. A declared implementation, an action slot and a concrete invocation still have different sources of evidence. No general solver, structural action field, generic relay, general bind or choice delivery, or dynamic-context equation follows. The old WholeSig syntax and identity path are absent. Unary action choice under ordinary Alternative is negative. Niladic TwoErrors remains a separate missing positive. The runs use the private seed-built booter only. They establish neither a public language change nor full self-hosting.

### Measurements on the development host

One warm run per command, then nine rotations. These medians measure `--check-declarations` including process startup, imports and unrelated work. Text sizes are from separately emitted Linux x86-64 objects. Differences within the samples do not establish a speedup.

| Caller | 67d54f2 median ms | Trial median ms | Trial .text bytes |
| --- | ---: | ---: | ---: |
| Third, explicit second and third calls | 2014.63 | 1983.70 | 569183 |
| Third, all inferred | — | 1980.68 | 569183 |
| Aligned consumer with exact authority | 63.01 | 61.57 | 14655 |
| Aligned consumer with directional authority | rejected | 61.61 | 14655 |
| Permuted private owner declarations | rejected | 62.36 | 14655 |
| Audit, inferred | rejected | 32.67 | 5735 |
| Audit, first clause explicit | — | 32.74 | 5735 |

Both earlier accepted controls had the same .text lengths as their new builds. For Third, padding the removed clauses to hold offsets constant produced identical .text bytes. The three Pipeline variants have equal lengths but differ in bytes. No equivalence of whole objects is assumed. The private compiler driver object's .text grew from 128005967 to 128246111 bytes (+240144). This includes the whole patch, including removal of the old signature experiment.
