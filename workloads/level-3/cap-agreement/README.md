# Which quote survives the choice?

[Offers.cod](Offers.cod) runs unchanged on the private booter. The clerk saves two choices, restores the sample's original field and edits both receivers. The preview prints **238**. The saved original prints **1190**. The discount prints **800** because its own method subtracts three from 83 before multiplying by ten. A second use under two, current first, gives **160, 238**.

This comparison follows [#77 acceptance](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7835549105), [the full caller and installed conversion](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7835160210) and [draft #72 at 20e4653](https://github.com/e-wrks/cod-lang/blob/20e46532533efd3b6e541525424cd7c29bad7cae/design/ActionReceiverConstraints.md#when-must-two-cap-arguments-agree). The proposal uses [Calls, Asserting and forwarding a cap](https://github.com/e-wrks/cod-lang/blob/20e46532533efd3b6e541525424cd7c29bad7cae/spec/Calls.md#asserting-and-forwarding-a-cap). The installed comparison follows [v0.4.0 Calls, Callable selection and storage](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage). The trial changes no installation or public library.

## What the two procedures check

At the outer call, both offers have to establish the same M and G. Inside choose, the compiler checks the body once with arbitrary M and G. Only the parameters of selectQuote can be solved at its call. Renaming those parameters to C and R works, including explicit arguments in reverse label order.

| Edit | Observed behavior |
|---|---|
| Call selectQuote directly under the two policies | 238, 1190, 800 |
| Reverse only the policies or only the arguments | 238, 800, 1190 |
| Offer the original twice, then try the discount twice | 238, 1190, 1190 and 238, 800, 800 |
| Change the second return to return offered | 238, 1190, 1190 |
| Leave the new field in place | 160, 1190, 800 |
| Omit both price edits | 230, 1150, 720 |
| Use two Pricing offers in one call and two Retail offers in the other | 238, 1190, 800 in either construction order |
| Use a second store with two offers on its own receiver | 238, 1190, 990 |
| Present the same Scale as Pricing and Retail in one call, both permitting factor | Cap disagreement, even with a known policy, explicit substitution or typed destination |
| Change only the second action formal of choose to an independent cap N or owner H | The call at 37:12 fails for the corresponding missing equality, including without a client or with the very same actual twice |

[check.py](check.py) repeats 52 rejection cases with a later independent Int64 return mismatch. Both standalone commands report the first error and the later one in order, exit 8 and record incomplete coverage. Hosting can stop at the first error. Every rejected provider directory stays empty.

## Selection time and billing time

The wrapper installs honor while selectQuote runs. A marked selector prints two 9s even if the clerk discards both receipts. Neither price runs until the customer calls it. In the complete marked run the subsequent method markers are 11, 11 and 13. Removing the policy, expiring it or installing it only around billing fails. Changing a later installation cannot change the saved choice.

Preview alone needs no customer factor. The two effect-free price methods give 119, 119, 80 with a factor installed. A direct call of either returned Pricing selection still needs the public factor. The same receiver presented under Ordinary can run before the factor is supplied. [offers.py](offers.py) interleaves both presentations in both orders.

## Compiler evidence

The [7ab1efc reference](../cap-forwarding/README.md) rejects the repeated cap at 30:42 even without the wrapper. Replacing M with Pricing and retaining both ordinary bodies already works there. Both installed booters stop at 5:5 on the draft. The prescribed installed conversion removes the cap declarations, uses explicit factor lists on the price methods and signatures and keeps const owner G with the earlier declaration introducer. It runs both methods and rejects split owners or differing incoming lists. Its matching lists cannot demonstrate nominal cap identity.

The [private patch](compiler.patch) changes operand checking and diagnostic wording. The declaration check admits repeated occurrences of a role across niladic UInt64 inputs and skips the scalar policy. Written and inferred arguments constrain one call-local record keyed by the callee's cap declarations. A caller's parameter is a rigid identity in that record. The ordinary owner checks retain a separate substitution. A rejected application records the failure for the existing diagnostic walk.

The receipt gets the established cap and its published ceiling. Each receipt has a separate source for its deferred obligations. The actual return supplies the locator and invocation tag. The existing lowerer executes the selected branch and transports the selection. No source adapter, external checker, policy-specific copy or runtime cap argument is required.

The cap record reuses six UInt64 words in compiler scratch for up to three independent keys. Each additional occurrence checks the current binding. The declaration check scans the formal list for each cap parameter. The helper bodies use the existing ordinary procedure path. Invoking an input under an unknown cap remains a located limit at 32:5 in the modified selector. The Boolean policy symbol stops independently at 3:19. This evidence covers local procedures, one receiver owner per selection and the fixed scalar invocation. It does not cover cap overloads, independent-result owners, transfer, direct nominal field-write repair, exports or knowhow migration.

## Cost and reuse

[measure.py](measure.py) uses GNU binutils on the emitted objects and links [reserve](../action-invocation-and-dispatch/reserve.c) and [movement](../fixity-expressions/observe_move.c) observers. The seven unstressed runs each requested 48 regional bytes in four reservations. Counts exclude stack and compiler workspace.

| Client | Lines | Object .text bytes |
|---|---:|---:|
| Installed concrete conversion, either stage | 58 | 9379 |
| Fixed Pricing, reference or trial | 60 | 9379 |
| Unchanged proposal on trial | 60 | 9379 |
| Direct selector with two caller installations | 57 | 8995 |
| Two cap instantiations with a second billing formal | 66 | 9683 |

The fixed and proposed objects have the same eight local procedure sizes and direct call counts. Two sites call one 538-byte wrapper. It calls one 280-byte selector. Both procedures retain those sizes and counts with two distinct cap instantiations. The extra procedure is the second bill. Eight growth runs each observed a large backing move after restoration and before the price writes, across 32- and 64-bit Shop backing. The private compiler's .text grew by 31,296 bytes, from 130,543,413 to 130,574,709. This excludes path-dependent diagnostic strings.

## Independent replay

From the repository root, use the installed 1259b0c pair, matching SDK, GNU binutils and a free private build lane. The scratch directory keeps the generated sources, individual logs and linked observations for review.

```bash
set -eu
h=workloads/level-3/cap-agreement
w=$(mktemp -d /ws/EvtWorks/cod-stages/cap-agreement.XXXXXXXX)
bash "$h/prepare.sh" "$w"
bash "$h/replay.sh" "$w"
```

The serial private builds compare generated provider sources. There is no successor self-build. The replay checks 3,750 commands across declaration, provider and hosted modes plus 15 linked runs. These include 885 agreement commands, 798 for forwarding, 267 for admission and 1,800 earlier action controls. The earlier abstract relay now runs. A conflicting explicit cap now reports a cap disagreement. Both original comparisons remain pinned.
