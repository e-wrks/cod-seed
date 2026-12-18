# Keeping a quote when the sample changes

[Quote.cod](Quote.cod) prints **150, 1190, 750** on the private booter. The preview sees the replacement price of 75 under its own factor of two. The saved quote still selects the first Scale and reads its new price of 119. The live quote sees 75. Both bills use the customer's factor of ten.

The [#77 inputs](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7834753021) are unchanged. The comparison follows [draft #72 at 2c36ce5](https://github.com/e-wrks/cod-lang/blob/2c36ce5504ba3876214a4167774c8609b8d5a1d9/design/ActionReceiverConstraints.md#can-one-helper-keep-both-caps), Calls §§ [Cap declarations and parameters](https://github.com/e-wrks/cod-lang/blob/2c36ce5504ba3876214a4167774c8609b8d5a1d9/spec/Calls.md#cap-declarations-and-parameters) and [Asserting and forwarding a cap](https://github.com/e-wrks/cod-lang/blob/2c36ce5504ba3876214a4167774c8609b8d5a1d9/spec/Calls.md#asserting-and-forwarding-a-cap). The installation follows [v0.4.0 Calls, Callable selection and storage](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage). This is a private experiment for review.

## What determines the price

| Input or edit | Observed result |
|---|---|
| Copy the original local price before or after the field write, inferred or annotated | 150, 1190, 750 |
| Read the field before replacement, directly or through keep | 150, 1190, 750 |
| Move that field read past replacement | 150, 750, 750 |
| Change the replacement's price to 54 after selecting it | 108, 1190, 540 |
| Put the returned quote back in the field and preview again | 150, 238, 1190, 750 |
| Bill live under three, then saved under seven | 150, 225, 833 |
| Stop after forwarding, then separately stop after preview | No output, then 150 |
| Return self.n in Scale | 75, 119, 75 |
| Keep another price in a second store | 150, 1190, 750, 590 |

[quotes.py](quotes.py) crosses both cap use orders, one and two returns, local and field reads on either side of the write, and six clause forms. All **96** programs run. The forms cover inference, both positional arguments, a positional cap, either label alone and reversed labels. Separate callers rename the binder, reverse its declaration order and use the word forall. The third cap Retail has Pricing's ceiling. A selection presented under Retail passes through keep and its own charge formal. A Pricing field or bill rejects it, as does an explicit Pricing substitution.

A marked keep prints 88 four times even in the caller that never invokes a selection. Installing six around a helper that reads factor itself prints four sixes before the three totals. Without that installation the same helper fails even if the customer stops before preview. The unmodified keep needs no factor. Missing or expired factor at either bill fails with both Scale bodies. Calling the saved or fresh Pricing selection directly also requires factor with the effect-free receiver.

## Implementation and bounds

[compiler.patch](compiler.patch) changes four CoD files in a private reconstruction of [4ed6c89](../cap-admission/README.md). The native booter checks, emits providers and executes the proposed source without a rewrite, external checker or adapter.

* A fresh local copy of a selected nominal receiver previously stopped before the consumer. The checker now checks a written contract and owner if present, copies the selected method and locator evidence, and preserves the original receiver. A field read already yields a stored action. The two paths retain their existing lowering.
* A contextual cap binder has its own declaration kind and occupies one public slot. The ordinary action parameter and result can refer to the same abstract identity. The body is checked with that identity even if unused. A mismatched return fails at 21:5. The older nominal generic path accepted an unmarked type parameter for this caller. The trial rejects passing a cap as that type argument.
* Each call obtains M from the established input, matches explicit arguments against the public slots and checks G with the existing owner correspondence. The result receives that cap, ceiling and source of incoming requirements. No cap crosses the runtime boundary. The existing receiver locator and entry tag travel with the owner evidence.
* The first implementation propagated all calls' requirements through the helper's shared formal and result. It charged the preview for the price's factor and rejected the complete caller at 42:1. The corrected path keeps the forwarding relationship per call. An immediate operation in the procedure body still contributes its own demand.

Both installed booters reject the proposed source at 4:5. They run [Earlier.cod](Earlier.cod) with an explicit list and a concrete helper. A direct local copy stops at 29:5 with code 2 and abstracting the incoming list into F stops at 29:26. The 4ed6c89 reference runs the concrete version and field copy, stops at 27:5 on the fresh local copy and at 20:46 on the proposed cap binder.

**First limits.** This covers one local ordinary procedure with one niladic UInt64 action input, a concrete cap at each call and one receiver owner per selection. Calling an input of unknown cap stops at 17:12 in the earlier generic bill probe. A second abstract helper returning keep(p) stops at 24:73 because the actual cap is still a parameter there. Two nested calls with concrete actuals work. Assigning the original nominal local price directly back to the field still stops at 38:5, separately from copying it to a fresh local or restoring the stored result. No general mutable-local analysis, exported caps, knowhow or operator migration, successor self-build, integration or installation is included.

## Cost of forwarding

[measure.py](measure.py) links native objects using the existing [reserve](../action-invocation-and-dispatch/reserve.c) and [movement](../fixity-expressions/observe_move.c) observers. The figures below use the default width and GNU size -A. Each unstressed run made **four regional reservations totaling 48 bytes**. This excludes stack storage and compiler workspace.

| Client | Source lines | Object .text bytes |
|---|---:|---:|
| Installed explicit helper on either stage | 39 | 7155 |
| Concrete Pricing helper and direct preview on reference or trial | 41 | 7155 |
| Direct local and field copies without keep | 37 | 6307 |
| Parameterized helper at Pricing only and direct preview | 41 | 7155 |
| Two concrete helpers, one per cap | 46 | 7667 |
| One parameterized helper, both caps | 42 | 7491 |

The proposed object has four direct calls to one 163-byte helper. The Pricing-only object has three. The two-helper object contains one more local procedure. Sharing the body saved 176 bytes compared with the two concrete helpers. The compiler's .text grew by 128,688 bytes, from 130,414,725 to 130,543,413. This measure excludes path-dependent diagnostic strings.

The eight growth runs vary the Shop backing between 32 and 64 bits. Each observed one large move after the field change and before updating the first price. The local copy, kept local, early field read and late field read all retained their predicted results.

## Replay

Use the repository root with the installed 1259b0c pair, pinned SDK, GNU binutils and a free private build lane. The scratch directory retains the generated clients, mode logs and observer traces until its owner finishes review.

```bash
set -eu
h=workloads/level-3/cap-forwarding
w=$(mktemp -d /ws/EvtWorks/cod-stages/cap-forwarding.XXXXXXXX)
bash "$h/prepare.sh" "$w"
bash "$h/replay.sh" "$w"
```

[prepare.sh](prepare.sh) builds the private seed and booters serially and compares generated provider sources with the installed bootstrap. [replay.sh](replay.sh) checks **2,862 commands** and 16 linked observations. The commands include 795 for forwarding, 267 for admission, 381 for action rebinding, 879 for nested forwarding, 264 for three stops and 276 for action intermediates. Rejected programs must leave empty provider directories. Eight invalid explicit clauses retain an independent later return error and incomplete status in both standalone modes. Hosting can stop at the first error.
