# One receiver, two field contracts

In [Readers.cod](Readers.cod), both fields initially select the same Step in g. Both expose L then R. The owner of the first input tree is R for other and L for direct. Before invoking either action the caller saves other, writes that selection into direct, and reads direct again.

| Use with roots(x,y) | Positional | Named | Expected |
| --- | --- | --- | --- |
| saved | [b,a] | [b → L,a → R] | first.before still sees the write of 41 to x |
| current | [a,b] | [a → L,b → R] | second.before sees 41 too |
| current with saved's clause | [b,a] | [b → L,a → R] | owner disagreement at the supplied actual |

Both labels exist in the last row. Using x and z in the same store makes the disagreement invisible. With y and x reversed the views both retain y then x. The corresponding [single-owner test](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7808783991) exposes N on one field and D on the other. Exchanging these labels fails at name matching.

This is a private [#77 comparison](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7816304151) under [v0.4.0 Calls, Callable selection and storage](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage), the proposed [public binder rule](https://github.com/e-wrks/cod-lang/blob/153992d34e121506a3c9257fb26959fb15ce1bb7/spec/Calls.md#public-binder-names-on-an-action-result) and [#82 declaration syntax](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/Source.md#generic-clause-introducers).

## Replay

Use the primary Linux x86-64 checkout with the existing SDK, runtime and provider objects from 1259b0c. Reserve one private build lane. The following commands create three private seed-translated booters in a fresh directory. They leave the installed tools and libraries alone.

```sh
set -eu
h=workloads/level-3/stored-action
work=$(mktemp -d /ws/EvtWorks/cod-stages/stored-action.XXXXXXXX)
bash "$h/prepare.sh" "$work"
bash "$h/verify.sh" "$work"
```

[prepare.sh](prepare.sh) reconstructs the [b441141 private profile](../mixed-owners/README.md) from its original archive and patches. The second build changes one name resolution call to put the field's inner declarations in scope. The third adds [compiler.patch](compiler.patch). The latter two reuse the first seed. Each driver uses its own library tree. The generated compiler providers match the primary ones byte for byte. This measures a private first stage. It does not establish self-hosting or seed execution of the individual examples.

[check.py](check.py) reads [the earlier fixtures](../action-invocation-labels/) and changes only declaration introducers in memory. Declaration checking, provider generation and hosted execution see the same inputs. The trial has 182 acceptances and 89 expected stops per command, including the separate projection limit. The driver checks for both files on provider success and an empty output directory on rejection.

| Input | b441141 | Field scope alone | Trial |
| --- | --- | --- | --- |
| Roots, local action | 41 | 41 | 41 |
| Field, unused | 3:22 | accepted | accepted |
| Slot, one owner | 11:22 | 19:22 | 41 |
| Readers | 18:5 | 32:23 | 41 |
| Stored, typed action field | 26:22 | 38:25 | 59 |
| Replaced, concrete receiver field | 59 | 59 | 59 |

The first stops occur at field declarations. Scope alone gets as far as the construction checks for the three used fields. The earlier flat action recipe cannot establish the correspondence between inner roles and view components.

## Construction, read and replacement

The local product layout already identifies the signature declaration. The checker reads that annotation for an initializer, projection or explicitly typed local. It uses the existing PublicInvocation fact. Inference copies the fact. The write checks placement, presence, family and access and compares the contracts by ordered input occurrences. Each output dependency must match that correspondence. The name map stays on the receiving declaration. At invocation, ordinary view matching establishes fresh actuals before the explicit clause is checked against that use. This path does not need to recover public names from a concrete entry.

* The matrix varies binder order and input order independently for each of two fields. All 16 writes run with three input pairs and three clause spellings, giving 144 successes. The driver also rejects all 48 crossed clauses that change an actual, including 24 with the same binder order. It repeats selected cases with explicit locals, distinct names and direct field calls.
* Flip validly returns the second target first. The checker rejects an invalid initializer and all 16 unread replacement variants that change this dependency. The checker reports the required L and supplied R and continues to the independent Int64 return error at 46:33. Hosting stops at the first error. Neither rejection produces a provider. Keeping the diagnostic only on the initializer lost the notes and the later error. The construction now carries the conflict for recovery.
* Stored saves step 1, writes step 7, then uses both in two independent contexts. The cursors go 0 → 1 → 8 and 5 → 12 → 13. A separate replacement uses a different method with a stored 2 and an addition of 5. Keeping just the old entry would fail. [moves.sh](moves.sh) links the original movement observer. At each of 32 and 64 bits for g, s and n2, it requires three actual large moves and final 59. The lexical width stays at default.
* [Survive.cod](Survive.cod) returns the selected source and tree through a borrowed pair. After the grammar and scratch regions close, the caller changes them to 71 and 59 and observes both through the result. Returning a scratch tree fails. The separate ordinary-loan version stops on re-offering a local result projection at 38:14. Returning the original inputs there works, but only the borrowed pair version forwards the selected projections.
* Other checks cover a writable field through a nonallocating owner, a readonly target, wrong placement, mismatched family, absent and late symbol supply, copied selections and local rebind. [verify.sh](verify.sh) also runs the previous mixed-owner and both factory suites with their movement controls.

## Representation and limits

The graph field uses the existing 16 bytes with alignment 8 at both widths. The first edge is a width-dependent receiver locator. At offset 8 only an executable tag goes into the graph, following [Regions, Executable identity in graph nodes](https://github.com/e-wrks/cod-lang/blob/153992d34e121506a3c9257fb26959fb15ce1bb7/spec/Regions.md#executable-identity-in-graph-nodes). A nominal write materializes the checked entry tag. A copied selection transfers the locator and tag together. A fresh read snapshots two lexical words. The receiver controller comes from the live owner. Dispatch uses the existing image table. These tags are for this image only. No durable reload was tested.

The caller prepares the view and reserves result words before sending the contiguous argument sequence. Allocating the result between arguments initially failed LLVM command construction with code 2. The caller now receives the filled view only after the exit check. Scalar calls need no such destination. No new runtime contract word, heap box or graph allocation for evidence was added. The checker uses up to three binder slots when reading the signature and reuses the bounded input and result comparison on deliveries. It reconstructs roles per checked use.

On this host the three driver object text sizes were 129,064,607, 129,064,607 and 129,286,879 bytes, an increase of 222,272 bytes. [sizes.sh](sizes.sh) measures the complete caller objects with the trial compiler.

| Caller | Text bytes |
| --- | ---: |
| Direct local call without Slot | 3,839 |
| Slot, including construction | 4,751 |
| Replaced | 20,735 |
| Stored | 20,879 |

The second pair includes different binding code as well as a change of dispatch. These measurements do not isolate dispatch time. The test covers local products with one view input, up to three fresh invocation roles, a local abstract family, and UInt64 or a local view result. It retains the existing profile limits for checked throws and unrepresented contracts. Imported field recipes, additional fixed view roles, arbitrary packs and persistent tags remain outside this evidence.
