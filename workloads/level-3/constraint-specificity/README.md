# Constraint specificity on two scanner readings

Two scans have serial 17 and different plants. [Client.cod](Client.cod) asks [route](Routes.cod) to compare them. With just [HasSerial](Models.cod), the selected method calls the serial fallback and returns **31**. Selecting [SameSeal](Plant.cod) keeps the same method and returns **30**. The tens digit identifies the method. The units digit is the result of the written call to `accepts(a,b)`.

This is a private compiler comparison from [4e1ea43](https://github.com/e-wrks/cod-seed/tree/4e1ea438e72dd47ca57e2fac3f0032601e2dc1a2). It tests the [#77 caller](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7821519728) and [#73 proposal](https://github.com/e-wrks/cod-lang/issues/73) under [#74 Calls, Proposed specificity for declared knowhow constraints](https://github.com/e-wrks/cod-lang/blob/bda12c8dcca87f8f07fc89356d745b468cb5fefa/spec/Calls.md#proposed-specificity-for-declared-knowhow-constraints). The [v0.4.0 duplicate positional signature rule](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#argument-binding-and-defaults) remains in force outside the experiment.

## Replay

Use the primary Linux x86-64 checkout with one free private build lane, the pinned SDK and the 1259b0c installation's runtime and provider objects. From the repository root run

```sh
set -eu
ulimit -s 65536
h=workloads/level-3/constraint-specificity
w=$(mktemp -d /ws/EvtWorks/cod-stages/constraint-specificity.XXXXXXXX)
bash "$h/prepare.sh" "$w"
python3 -B "$h/verify.py" "$w"
python3 -B "$h/verify.py" "$w" matrix all
bash "$h/controls.sh" "$w"
```

[prepare.sh](prepare.sh) reconstructs the earlier private compiler with the [mixed-owners assembly](../mixed-owners/assemble.sh), including the [54bf281 selection work](../generic-action-architecture/README.md#selection-audit) and #82 declaration spelling. The same private seed translates this baseline and a copy with [compiler.patch](compiler.patch). Both provider files must agree with the installation. Neither compiler is installed. The private case uses normal module selection, compiler specialization, checking, provider generation and hosted native execution. Python generates inputs and checks the observations. It supplies no winner to the compiler.

[Vendor.cod](Vendor.cod) preserves the [5fde2e3 scanner declarations](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/docs/IdiomaticCoD.md#declare-a-relation-in-your-own-library). Both readers in this experiment stop at 22:21 on `defaults via`. The executable copy spells that relation `derives from`, as in the [earlier library](../../level-2/knowhow/relations/Vendor.cod). This substitution is confined to the disposable test inputs. To run the first two interpretations by hand, use

```sh
mkdir "$w/demo"
cp "$h"/*.cod "$w/demo/"
sed -i 's/defaults via/derives from/' "$w/demo/Vendor.cod"
"$w/trial/build/bin/cod-booter" --run "$w/demo/Client.cod"
sed -i '1iusing "./Plant.cod" SameSeal;' "$w/demo/Client.cod"
"$w/trial/build/bin/cod-booter" --run "$w/demo/Client.cod"
```

The first trace is 3, 7, 31. The first two numbers come from actual serial reads. The plant implementation skips both. The directory named by `w` belongs to this replay and can be retired after the last consumer exits.

## Declaration, application and operation

The original private compiler already produced both scanner results on the written order. It accepted an unused duplicate, lost the later error on ambiguity and failed a distinct Manifest call if `SameSeal[A]` came before `SealMatch[A,B]`. One isolated Parser method also ran with neither required parent selected.

* **Declaration.** For the aligned inputs, the method supplies binder ordinals. The comparison uses the original head identity and ordered ordinals. It follows forced reductions and mandatory unary head edges. Membership ignores multiplicity. The same code checks an unused family before publication and constructs its terms at a demand. When both operands are T, the reduction to SameSeal is forced. Methods 1 and 3 then duplicate each other. Independent A and B preserve the distinction.
* **Application.** The actual reduced head and actual type arguments identify a reusable proof within this call. A shared implementation leaves the written requirement site intact. Missing evidence removes a candidate. Ambiguous evidence and an exhausted expansion stop the call. Among eligible methods a strict superset dominates, after rejecting equal sets. Only the maximal pair supplies notes on a crossed call.
* **Operation.** The winning body uses the requirement that declares the requested operation. A unary proof seen earlier can supply a related operation without satisfying the written binary call on distinct operands. The explicit head takes priority over such a mapping. The native body still checks the actual inputs, result and supply. The support is bounded to one requested operation per body.

The [aligned caller](https://github.com/e-wrks/cod-lang/blob/bda12c8dcca87f8f07fc89356d745b468cb5fefa/design/CapabilitySelection.md#when-the-actual-types-coincide) gives these observations through the original name and a rename, in both declaration orders.

| Methods | Two scans with serial fallback | Two scans with plant override |
| --- | --- | --- |
| 1 and 3 | 31 | 30 |
| 1, 3 and 5 | 3 and 5 tie | 3 and 5 tie |
| 1, 3, 5 and 7 | 71 | 70 |

The four-method family on a [distinct Manifest](Manifest.cod) prints 9 on entry to the direct match, then 11, 31, 51 or 71 for neither, just Scan, just Manifest or both having SameSeal. Changing the serial to 19 changes the observed match bit. Reordering the proofs and renaming the binders, head and operation preserve the result. A client selecting the original route and classify together executes the same selected body twice.

On the crossed call the error is at Client 8:12. The notes identify `SealMatch[A,B], SameSeal[A]` and `SealMatch[A,B], SameSeal[B]`. Method 1 contributes no note. A later return mismatch survives at 12:33 in declaration and provider checks. The call remains incomplete, with exit 8. The unused T duplicate is at Routes 7:8 and its later mismatch at 12:33. The one-diagnostic limit retains the first finding. Failed checks produce no provider. Hosting can stop at the first error.

## Mandatory evidence after reduction

The [first trial](https://github.com/e-wrks/cod-seed/tree/4a9b25ca1c9ba88c5998b8dcccbbf80ed037fa75/workloads/level-3/constraint-specificity) missed a prerequisite on the target of a reduction. In a disposable Vendor, remove the final fallback and declare `SameSeal[T] ∀[HasSerial[T]]`. Keep the rule reducing `SealMatch[T,T]` to SameSeal. Select Plant's SameSeal and just Scan from Models. The plant operation is available, but its mandatory HasSerial proof is missing.

The old singleton shortcut inspected only the written head. The family path could select or reuse a block for the reduced head without checking the new parent. Both allowed method 1 to return 10 and publish a provider. The correction follows possible reductions when deciding whether a singleton needs the full check. A declared T forces the reduction during declaration checking. If only the actual arguments coincide, the checker expands the reduced head's prerequisites into the unused tail of the existing proof buffer. It checks them even on a cache hit. These rows participate in eligibility only. The declared ranges still determine duplicates, specificity and the operation requested by the body.

| Caller with the modified Vendor | Without HasSerial on Scan | With HasSerial on Scan |
| --- | --- | --- |
| Two scans, only method 1, independent A and B or shared T | Missing proof | 10 |
| Two scans, methods 1 and 3 in either order | Missing proof | 30 |
| Two scans, method 3 explicitly adds just HasSerial[A] | Missing proof | 30 |
| Two scans, methods 1, 3 and 5 | Missing proof | 3 and 5 tie |
| Scan and Manifest, methods 1 and 3 | 9 then 11 | 9 then 31 |

The last row calls the direct binary implementation. It does not reduce. Both the invoking and constant singleton bodies reject the missing proof at Client 9:12. Independent return checking still finds 13:33 and no provider is emitted. The checks also cover a transitive HasTag, incoherent parent evidence and an unused duplicate forced by T. A call with both `SealMatch[A,B]` and `SealMatch[A,A]` has a separate limit. The constant body selects method 3 and the equivalent spelling with SameSeal[A] detects a duplicate. The body using `accepts(a,b)` cannot yet identify the operation site among the two applications and stops at the call.

The normal replay includes these checks. To reproduce the old failure in the same scratch directory, optionally build the pinned predecessor in the free lane after the main build finishes.

```sh
mkdir "$w/prior"
cp -a "$w/base/booter" "$w/prior/"
git show 4a9b25ca1c9ba88c5998b8dcccbbf80ed037fa75:"$h/compiler.patch" |
    patch -s --batch --fuzz=0 -d "$w/prior" -p1
bash "$h/../mixed-owners/build.sh" "$PWD" "$w/prior" "$w/base/build/bin/cod-seed"
python3 -B "$h/verify.py" "$w" prior
```

## Coverage and costs

[verify.py](verify.py) checks 235 declaration cases, 235 provider cases and 223 hosted cases on the trial, plus eight baseline cases per command. These counts include expected stops. [model.py](model.py) predicts the separate finite comparison over 36 evidence combinations and all 15 nonempty subsets. Comparing substituted proof sets would turn 27 winners into ties and add method 1 to three existing ties.

| Enumeration | No applicable method | Unique winner | Incomparable maxima |
| --- | ---: | ---: | ---: |
| 540 model inputs | 280 | 236 | 24 |
| All 2,304 native hosted orders | 1,127 | 1,081 | 96 |

The hosted runner compares every order against the model, including exact operation traces and both notes on each ambiguity. `matrix` without `all` runs just one order per subset. The full replay can also be divided by world index with `matrix all i n` for each zero-based shard i of n.

The fallback-only inspect pair ties on HasSerial alone and on both ordinary implementations. SameSeal alone chooses the first method. An explicit joint requirement wins whenever both are satisfied. The [earlier type-parameter controls](../generic-action-architecture/rank.py) still pass 17 cases per command via [controls.sh](controls.sh). The additional tests cover Recover through Parser and directly to Monad, repeated edges, an alias, a different argument, missing prerequisites, no converse, conflicting evidence and a missing symbol after selection. Cyclic declarations stop at the requirement for an earlier or imported head. This is a bounded order restriction. The literal [cap action example](Cap.cod) from [#74](https://github.com/e-wrks/cod-lang/blob/bda12c8dcca87f8f07fc89356d745b468cb5fefa/design/CapabilitySelection.md#selection-with-a-single-computation-family) stops at 3:13 and 8:13, code 24. The Policy observations concern ordinary type parameters only.

The patch adds 299 lines and removes 71 across three compiler files. Declaration checking adds a walk over staged headers. Each aligned family uses a temporary method range per candidate and the earlier aggregate capacity of 16 terms per written requirement. A term now carries six 64-bit fields instead of five. The four scanner methods write eight requirements, reserving 128 slots or 6,144 bytes of term payload per comparison, up from 5,120. Application reuses proofs by a linear scan. Rank uses pairwise membership on short ranges. Two requirements with a total of 32 expansion rows pass. Row 33 gives a located profile limit before selection. No runtime evidence table was added.

Relative to the first trial, the correction adds 40 lines and removes 15 in OperandChecking. It keeps the same buffer capacity. With methods 1 and 3 on the modified scanner and two actual scans, four declaration rows and two extra parent rows fit in the 48 reserved slots. A distinct direct match adds neither extra row.

The trial compiler executable was 238,208 bytes larger than the baseline here, including 12,288 bytes added by this correction. The fallback caller objects compared byte for byte at 8,704 bytes each in the controls directory. Embedded paths can change sizes. These are storage observations only. The comparison covers fixed binary readonly loans with aligned positional type binders, two independent readonly owner roles, visible imported heads and one or two type parameters. It does not establish mixed owner priority, general implication, arbitrary generic bodies, conditional implementation ranking, cap support or a language change.
