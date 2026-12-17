# Explicit owner arguments across ordinary imports

Private follow-up to [7bc0ded](../scoped-unification) for [cod-lang #77](https://github.com/e-wrks/cod-lang/issues/77) and [#78 at 55ce912](https://github.com/e-wrks/cod-lang/blob/55ce912ed0291eb7d81a85a1757a752b0a11e30b/design/ParameterUnification.md#when-an-inapplicable-overload-changes-a-call). The relevant rules are working [Calls § Declaration and call clauses](https://github.com/e-wrks/cod-lang/blob/55ce912ed0291eb7d81a85a1757a752b0a11e30b/spec/Calls.md#declaration-and-call-clauses) and v0.4.0 [Calls § Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#incoming-bindings-and-checked-departures).

## Replay

Use the primary root with its installed 1259b0c artifacts and pinned SDK. Set `prior` and `trial` to two fresh private directories. Build serially. Both scripts stage the historical sources, compare the generated provider files and link a private first stage.

```bash
ulimit -s 65536
d=workloads/level-3/explicit-call-admission
s=workloads/level-3/scoped-unification
bash "$s/build.sh" "$prior"
bash "$d/build.sh" "$trial"
before="$prior/build/bin/cod-booter"
tool="$trial/build/bin/cod-booter"
python3 "$d/check.py" "$before" --baseline
python3 "$d/check.py" "$tool"
bash "$d/objects.sh" "$tool" "$before"
bash "$d/clauses.sh" "$tool" "$trial/build/bin/cod-seed"
bash "$s/moves.sh" "$tool"
bash workloads/level-2/argument-defaults/loans.sh "$tool"
python3 "$s/check.py" "$tool"
```

The verified run included 78 baseline cases per mode and 228 trial cases per mode across declarations, provider generation and hosting, including intended rejections. Two more diagnostic walks checked later findings. The 139 previous cases per mode, nine forced moves, loan suite and private clause replay also passed. The installed compilers and libraries remained unchanged.

## Why 1731 disappeared

[Run](Run.cod) calls [fee](Fees.cod) as charge. Its two loans refer to 17 in red and 31 in blue. The public slots L and U select those owners. The [Boolean overload](bool-overload.inc) needs one owner and a Boolean tier. In the original 7bc0ded experiment adding that inapplicable overload in either position made the explicit call work. Removing it caused the positional call to reach the unconsumed-clause diagnostic at 9:56. The labeled call stopped at 9:52 with code 2. The local and inferred controls gave 1731.

The family already published each role's ordinal and spelling at its first loan. The singleton published the anchor but omitted this information. Its positional path also went directly to the selected signature without checking the clause. Its labeled path ran the owner projection but left no receipt for the final check.

The private patch shares publication and the existing two checks. A positional call checks the signature's public slots against the written actuals. A labeled send uses each candidate's parameter projection first. The selected call acknowledges the checked clause. This avoids constructing a synthetic family or allocating a projection for ordinary positional calls. It also avoids a second comparison in written order after a labeled send. Arity-only dispatch cannot acknowledge an unchecked clause. The final validation of leftover clauses is unchanged.

## Distinguishing cases

* The Boolean method is selectable. With the same x twice, true and R it returns 34. The numeric competitor from the earlier experiment is also selectable. The shared inputs 17 and 43 give 60. Specifying just U, or L and U, changes the answer to 1743 with both send forms. Reordering a singleton's owner declarations changes the required positional clause to `[blue,red]` while leaving its labels intact.
* The procedure variant requiring @rate only in the Boolean method still needs a supply for the numeric call. With 59 installed it returns 1731. Moving the read to the winning method gives 1759. Omitting the read altogether permits the unsupplied call.
* The two bad calls at 9:5 and 10:5, their enclosing return at 11:12 and a later return at 13:33 produce four independent findings in declaration and provider modes. Incomplete checking is reported with exit 8. No provider files are written on failure. An earlier change classified all explicit call mismatches as owner failures. That also changed a generic visitor diagnostic in the clause suite. The patch retains failures at ordinary admission sites instead.
* [The private replay adjustment](clauses.diff) covers only WrongInput in the earlier call-clause suite. Even the unmodified 7bc0ded private compiler gives exit 8 with code 6 and incomplete coverage there. The original script expects 1 or 2. The private replay requires 8, the exact location, code and notice for that declaration check. The hosted rejection and other script expectations stay intact.

## Two operands and four public slots

[The relay](../scoped-unification/Infer.cod) always calls `relation(a, b) where [U,V]` in these tests. [Both](../scoped-unification/Both.cod) first exercises the shared store, then uses separate stores. Only the second application receives the test clause. Both ParcelOrder and Aliased give 41/42/43 twice with each valid form. These observations already held on the previous private build.

| Outer clause | A,B,U,V | U,A,B,V |
| --- | --- | --- |
| Inferred or just `[Parcel -> A]` or `[shipping -> U]` | Pass | Pass |
| `[warehouse -> V,shipping -> U]` | Pass | Pass |
| `[Parcel,Limit,shipping,warehouse]` | Pass | Code 5 |
| `[shipping,Parcel,Limit,warehouse]` | Profile limit | Pass |
| `[Parcel,Limit,warehouse -> V]` | Pass | Code 5 |
| Correct order but Parcel in B | Code 2 | Code 2 |
| Correct order but swapped owners | Code 5 | Code 5 |
| `[shipping -> L,warehouse -> R]` | Code 9 | Code 9 |
| `[shipping,warehouse]` | Profile limit | Profile limit |

The relay's constraint consumes no slot. The generic clause checker already has the ordered declaration rows and compares type identities separately from actual owners. An owner in a type position can stop at the unsupported-type gate. That stop does not establish a precise kind diagnostic.

The separate [direct operation](../../level-2/knowhow/Direct.cod) succeeds under inference. Adding just `where [shipping,warehouse]` at the cross_cmp call stops at 14:77. Both public and private labels reach the same unsupported profile. The generic relay supplies a working route at the cost of an extra declaration. Extending the direct path would require checking the exposed requirement against concrete arguments before handing off to a fulfillment. The ordinary fixed signature alone cannot supply that correspondence. No direct operation support or generalization is claimed here.

## Verification and limits

The cost of the change falls on compiler-side signature publication and explicit clause checking. Positions and interned spelling spans reuse OwnerLabel on the existing input rows. The singleton positional check uses the existing binder scratch sized by arity. The inferred path skips that scratch. No new runtime argument or dispatch lookup is involved. With source positions preserved by padding the removed clause, [objects.sh](objects.sh) found identical 3799-byte .text sections in the inferred baseline, inferred trial and explicit trial on Linux x86-64. The private compiler driver object's .text grew by 33696 bytes (128246111 to 128279807). These figures do not measure speed or establish whole-object equality.

The additional facade `export from "./Fees.cod" fee as duty;` followed by `using "./Forward.cod" duty as charge;` preserves the same labels. The baseline repeats both failures there. The trial accepts both valid sends and rejects exchanged owners. A separate exploratory edit using `export import "./Fees.cod" fee as duty` hit the import interpretation limit even under inference on both builds. The distinction between those forms remains outside the fixed-signature trial.

The inherited publisher represents owner labels at first UInt64 loan occurrences. The trial adds no general binder metadata for missing anchors, mixed parameter kinds or additional result placements. A second rejected recovery variant affected the Regional placement diagnostic. The final comparison preserves separate handling of placement and static qualification. The visitor and placement controls both retain their prior status. No changes to installed compilers, public library, runtime, direct knowhow operation admission or action contracts.
