# Which reader did the factory return?

[Pick.cod](Pick.cod) returns either a one-step or a seven-step reader from one procedure. The same later expression `chosen(two) where [n2,s2]` advances a fresh cursor from 5 to 6 or 12. The action borrows its receiver from g. Supplying a second controller for the same G at the factory call fails. The same check rejects an explicit G that disagrees with the two actuals. The source, cursor and tree come from the invocation. Those owners play no part in choosing the branch.

This private comparison follows [the #77 cases](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7809365424) and [draft #72 at b39dc50, Calls § Explicit arguments of an action invocation](https://github.com/e-wrks/cod-lang/blob/b39dc5055f821b1993e49d88b861a5574538b61a/spec/Calls.md#explicit-arguments-of-an-action-invocation) and [§ Public binder names on an action result](https://github.com/e-wrks/cod-lang/blob/b39dc5055f821b1993e49d88b861a5574538b61a/spec/Calls.md#public-binder-names-on-an-action-result). The [earlier comparison](../action-invocation-labels/README.md) retains its own draft expectations. The [compiler patch](compiler.patch) applies only to that private build.

## What determines the public contract?

The checker resolves inner binders in each action signature while retaining the enclosing owner for the receiver. It matches the two input views in component order. The existing owner equations associate each fresh binder with its counterpart. They also constrain every output component. The compiler checks the input and output declarations, access, owner requirements, capability and placement separately from the names.

| Change | Observation |
| --- | --- |
| Omit the result, agree on N,S,P or N,P,S | Inference preserves that order. Reversing the returns reverses the two outputs. |
| Omit the result, disagree on the second position | Both returns are cited, including in an unused procedure. The two notes name S and P. The author must declare the action result before the outer owner clause. |
| Declare N,S,P | Either branch accepts `[n2,s2]` and rejects p2 in the second position. |
| Declare N,P,S | Either branch accepts `[n2,p2]` and rejects s2 in the second position. |
| Call the returned reader twice on independent contexts | The sums are 16 and 28. The earlier result still reads its own source and tree. |
| [ChooseRoots.cod](ChooseRoots.cod) | Independent public Before and After roles admit a consistent private permutation. One actual may fill both roles. Split and reversed inputs retain the corresponding live targets. Both calls return 41. |
| Change only the second result to Roots[V,U] | The offending return uses After for component 1 where Before was required. Changing the order of the declarations cannot repair it. |
| [Established.cod](Established.cod) | A source procedure exposes `Before,After` even though it received L,R. This established result participates in inference. Changing just the other input back to L,R creates a name conflict. |

The invocation now uses ordinary positional matching. An in-position label advances the position. An out-of-order label requires labels on the remaining arguments. The earlier driver restores the eleven positional successes and scoped `[n,s,p]`. It checks the three ordering violations at the offending positional arguments, the wrong first owner in Third and the separate stale, duplicate and unknown cases.

## Selection and execution

A public agreement can be checked without a call. Each normal return must match the written result or agree with the other sources. A diagnostic retains both sites and the names in conflict. The failure path invalidates a provisional signature. Standalone checks leave affected bodies outstanding and report the later independent result mismatch within the diagnostic cap. This bounded recovery does not promise to resume every statement in a dependent body. Hosting can stop at the first failure.

The private path supports local single-view procedures returning a view, with up to three invocation owner roles. Concrete receivers are closed local products. The selected declaration, local method header, procedure kind, entry, input transport, failure information, proof and actual receiver owner must agree for the direct call. Each actual is checked against its formal, including the ordered result dependencies and family identity. The nominal entry comparison relies on the existing restriction to closed, zero-type-argument products. A common declaration in an open generic family would need its actual substitutions and transport checked too. The profile excludes incoming symbol and checked exception requirements. The entry comparison conservatively includes all the scoped action arguments. It does no branch prediction or reachability pruning.

The factory returns the ordinary two-word action descriptor. The named binding uses the returned locator with the actual controller. Only the statically agreed entry comes from the proof. The invocation prepares its own view arguments and fresh caller result slots. [moves.sh](moves.sh) changes the steps after selection, grows g before invocation and grows s2 and n2 after invocation. At each regional width, 32 and 64, the linked observer requires six large moves across both calls and the outputs 7 and 16. The program updates the source and tree through their original bindings and rereads them through the result.

### Limits kept observable

* In [check.py](check.py), `other_method` gives just the second reader an independent method with the same public contract. Both factories and both bindings work without invocation. Calling through the result stops at the invocation. The two possible targets no longer prove a single prepared entry. Supporting this case needs a dispatch plan that relates the returned selection to its entry and transport. The private patch adds no dispatcher.
* The named intermediate works with an explicit `where [g]` on the factory and a separate clause on the action. Removing the local and writing `pick(useA,left,right) where [g] (two) where [n2,s2]` reaches the stored-action call path at 47:19. That path lacks the named binding's preparation step even with identical entries. The control records this profile stop separately from a genuine entry disagreement.
* This is a local comparison. It leaves general packs, action fields, cross-module result publication and niladic choice outside the experiment. The earlier suite retains the field and explicit direct receiver stops.

## Implementation cost

The compiler reuses the existing three-pair owner equation set. For each public comparison it examines at most three input roles and three output roles and prepares two three-element arrays of binder sites. It keeps the annotation, first delivery site and common-entry evidence in the existing callable alternatives. Each note uses a measured diagnostic buffer on the failure path. The runtime keeps the existing controller and locator transport and the caller's own result slots. The trial adds no runtime type table or application adapters.

On Linux x86-64, `driver.o` text grew from 128,466,703 to 128,866,559 bytes, a difference of 399,856 bytes at the pinned build settings. This measures the unoptimized compiler object alone.

## Replay

Use the Linux x86-64 primary checkout with the pinned SDK and existing 1259b0c build outputs. Set `prior`, `labels` and `trial` to three unused private build directories. Build serially. Each driver compares both generated provider files with the installed build inputs. The trial uses the same trusted translator as the earlier label comparison. There is no installation or full successor selfcheck.

```bash
ulimit -s 65536
h=workloads/level-3/action-factory-results
bash workloads/level-3/integer-zero/build.sh "$prior"
bash workloads/level-3/action-invocation-labels/build.sh "$prior" "$labels"
bash "$h/build.sh" "$labels" "$trial" "$prior/build/bin/cod-seed"
tool="$trial/build/bin/cod-booter"
python3 "$h/check.py" "$labels/build/bin/cod-booter" --baseline
python3 "$h/check.py" "$tool"
bash "$h/moves.sh" "$tool"
bash "$h/earlier.sh" "$tool"
size -A "$labels/build/driver.o" "$trial/build/driver.o" | grep '^.text '
```

[check.py](check.py) expects eight baseline stops on the old compiler and 134 results per command on the private trial. It checks declarations, C provider generation and hosted execution. Each negative requires an empty provider directory. [earlier.sh](earlier.sh) runs 74 invocation cases and 139 scoped cases with revised expectations, followed by the loan and receiver movement controls, 149 overload cases and 228 explicit call cases. Counts include the intentional limits above.
