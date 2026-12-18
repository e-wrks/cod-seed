# Ordinary without receiver membership

**The three original clients run unchanged with one imported implementation of Monad[Ordinary].** Each action names the same empty cap. None of the clients needs an extra conformance declaration, parent edit, adapter or additional operation.

| Native input | Answer | Membership edits removed |
| --- | --- | --- |
| [WidthBind](../bind-widening/WidthBind.cod) | 42, 141, 400 | Four declarations |
| [PickBind](../bind-loan/PickBind.cod) | 50, 49, 49 then 50, 50, 49 | Two declarations and a parent on Pick |
| [OrdinaryFee](OrdinaryFee.cod) | 42, 3, 141, 400, 3 | Four declarations in the comparison with an abstract Ordinary |

These are the [#77 callers](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7845251306) for [draft #72 at 7262cb7, Calls § Asserting and forwarding a cap](https://github.com/e-wrks/cod-lang/blob/7262cb728ab521316f65962a389b79e3a3ec759f/spec/Calls.md#asserting-and-forwarding-a-cap). Admission uses the outstanding requirements after local discharge under [v0.4.0 Calls § Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#incoming-bindings-and-checked-departures). The earlier [passability](../bind-passability/README.md), [widening](../bind-widening/README.md) and [loan](../bind-loan/README.md) profiles remain separate controls.

## What changed

[callers.py](callers.py) makes exactly two substitutions in the previous 16-line provider. It changes `export type Ordinary;` to `export cap Ordinary;` and removes `<: Ordinary` from Bound. The method still constructs the pair and its receiver still runs `self.next(self.first())`. The existing two-line facade re-exports the operation from Core and the names from Provider. The relative import and the private `val const A` marker on the requirement, implementation and field stay in place. The current comparison adds no new marker. The staged requirement still uses the earlier index binder. Literal existential formals and general cap parameters in knowhow declarations remain open.

On the previous private compiler the inline publication stops at Provider 2:12. A separate publication reaches the unary field at 6:41. Both forms run here. With just the publication and admission paths working, the first calls stopped at 22:20, 30:22 and 27:20 respectively. The old delivery check reconstructed the result family from Bound's abstract parent. That loses the declared cap as soon as Bound has no parent.

[compiler.patch](compiler.patch) separates three checks.

1. **Presentation.** Publish an empty cap with a distinct export kind, defining identity and declaration site. Resolve it through the selected module, including aliases and re-exports. The checked method, invocation signature and actual owner must agree before the cap can be asserted. The method's outstanding needs must fit the ceiling even for an unused binding.
2. **Operation.** The operator must be visible and the effective interpretation must supply a matching implementation. A cap without an implementation suffices for an idle assertion. Attempting to bind under it fails. A second empty cap with a different declaration cannot take the place of Ordinary. Neither can another module's identically named cap at the same position. Two names for the original selection agree.
3. **Delivery.** Check both operands against the selected method, including the actual continuation formal. The declared result must refer to the same cap and the completed invocation must fit its empty ceiling. The ordinary type path still checks the actual parent. Removing that parent from an abstract provider fails even with four valid receiver memberships. A cap cannot serve as a data parent or field type.

The compiler runs the original CoD, including the provider's actual body. There is no host model or external application specialization. The compiler patch stays in the workload. It does not change installed or public tools.

## Timing and diagnostics

Replacing the customer's three with 19 changes only the two surrounding fee reads. Changing the inner 100 to seven gives 42, 3, 48, 307, 3. Without the surrounding reads the caller can omit the outer supply. An internally covered helper works too. Reading the fee before installing it or during preparation of the installation leaves a requirement.

Removing the inner installation rejects the Large action at 25:5 even when all binds and calls are removed and the ambient fee is live. The note points to Provider 2:8, or 4:8 after moving the declaration. An independent bad return at 29:33 remains visible in declaration and provider checks. Hosted checking can stop at that return before symbol checking. If startup also lacks the required fee, the existing startup diagnostic at 34:1 can mask admission. Failed provider commands leave empty directories.

[LocalFee](LocalFee.cod) and [LaterFee](LaterFee.cod) retain the installed spelling, explicit Promote step and historical incoming lists. Both installations pass all 15 cases each. They stop on OrdinaryFee at 23:29. With both historical lists and a delayed installation, three gives 42, 44, 303 and 19 gives 42, 60, 319. An idle declared action needs no installation. Installing only after the first demand fails. Those observations establish timing under the old lists.

## Measurements

[observe_caps.py](observe_caps.py) links each unchanged client and its earlier type-based counterpart on the same private driver. For each pair the native procedure size multiset, client object .text size, reservation count and requested bytes agreed.

| Client | Lines with memberships | Original lines | Client .text bytes | Requests | Bytes requested |
| --- | ---: | ---: | ---: | ---: | ---: |
| WidthBind | 33 | 29 | 10,595 | 7 | 107 |
| PickBind | 43 | 41 | 11,503 | 14 | 180 |
| OrdinaryFee | 40 | 36 | 11,027 | 7 | 107 |

The private patch changes ten compiler files. The driver object's .text grew from 130,995,711 to 131,143,535 bytes on this host, an increase of 147,824. The empty cap adds a checked interface row with its source position. There is no additional runtime witness, allocation or lookup on the tested call path.

Separate observer clients add only a native marker and calls around the relevant entries. Construction records 1 alone per fixture. The width sequence gives 1, 10, 11, 21, 10, 11, 20, 12, 20. The counter sequence gives 1, 10, 11, 20 for Add and 1, 10, 11, 30 for Increment. Failed producer cleanup stops at 1, 10, 11 and preserves 41. The counter plans survived two observed moves per regional width at 32 and 64. The fee receiver uses its own installation without an observer.

## Replay

Use the preserved 1259b0c installation, native archives, pinned SDK and repository history. On the serial private lane, from the repository root run

```sh
trial=$(mktemp -d /ws/EvtWorks/cod-stages/bind-cap.XXXXXXXX)
bash workloads/level-3/bind-cap/prepare.sh "$trial"
bash workloads/level-3/bind-cap/replay.sh "$trial"
```

[prepare.sh](prepare.sh) stages the previous compiler and builds the patched copy with the same private seed. [baseline.sh](baseline.sh) takes the installation snapshot before either build. [check.py](check.py) uses declaration checking, C provider generation and hosting on each complete input. [replay.sh](replay.sh) also reruns the previous nominal loan and width clients and their provider agreement checks. The printed directories retain complete inputs and logs.

This is private evidence for the empty exported ceiling in these local receivers and the two stored selections of this provider. Publication of a nonempty cap is a located limit. Local nonempty caps keep their earlier checks. The trial does not add cap inheritance, change the selected operation syntax, or address general forwarding or public integration.

The verified run retained **248 logs per mode, 744 commands**. The installed fee controls account for 90, the previous stops 18, the new cap cases 234 and the earlier abstract clients and agreement checks 402. All 327 admissions and 417 rejections matched, with no failed provider output. With the three applications still present, the uncovered fee and later bad return also appear together at 25:5 and 36:33 in both checking modes. Those modes report incomplete checking because generic calls remain pending. All 14 linked executions and 50 preserved installation hashes matched.
