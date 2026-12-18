# Which price can a sample call?

The private booter runs [Sample.cod](Sample.cod) verbatim. The same price selection gives **230** inside the sample and **1150** on the bill. Removing the local factor rejects the binding of `test` to `Ordinary` even when the customer's factor is already installed and nobody calls `test`.

The caller comes from [draft #72 at b203995](https://github.com/e-wrks/cod-lang/blob/b2039958490048f6434e00c5b1e81192ee6066bf/design/ActionReceiverConstraints.md#what-can-an-empty-cap-admit). [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7833777117) supplies the comparison and [Explicit.cod](Explicit.cod). The experiment follows the draft sections on [cap declarations](https://github.com/e-wrks/cod-lang/blob/b2039958490048f6434e00c5b1e81192ee6066bf/spec/Source.md#cap-declarations-and-binders), [admission](https://github.com/e-wrks/cod-lang/blob/b2039958490048f6434e00c5b1e81192ee6066bf/spec/Calls.md#asserting-and-forwarding-a-cap) and [public requirements](https://github.com/e-wrks/cod-lang/blob/b2039958490048f6434e00c5b1e81192ee6066bf/spec/Calls.md#head-prerequisites-and-implementation-environments). Family checking follows [v0.4.0 Calls, Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#incoming-bindings-and-checked-departures). This is private evidence for review.

## Two checks

A receiver qualifies when the symbols it still needs after its own installations fit the chosen cap. Once a caller knows only the written price contract, it must cover every symbol that contract allows.

| Change to the caller | Native result |
|---|---|
| Repeat the sample and the bill | 230, 1150, 230, 1150 |
| Remove the customer factor and stop before the bill | 230 |
| Keep the bill with the customer factor missing or expired | Uncovered supply at the call of demo |
| Remove the sample's installation, even in an unused demo | Admission error at the action binding, with the declaration of Ordinary as the related location |
| Return self.n and present the same Scale separately as Ordinary and Pricing | 115 before installing factor, then 115 through Sample and 115 through bill |
| Keep that effect-free receiver but remove the local or customer factor | Missing local factor prevents admission of Sample. Missing customer factor leaves bill uncovered. |
| Add audit to Pricing and give Sample zero and the customer one | 230, 1150 |
| Now add audit to the computed price | 230, 1151 |
| Remove either audit supply in either version | The missing local audit prevents admission. The missing customer audit leaves the bill uncovered. |
| Read audit directly or through two procedures under the original Pricing | Rejected at the unused price binding even with audit available |

[clients.py](clients.py) also calls pick on a UInt64 while only its Boolean overload needs audit. In both declaration orders, that family requires audit. A local supply or a sufficient ceiling works. Giving the Boolean overload a different name removes its obligation from pick. Importing the same factor twice under different names preserves admission. Importing an identically spelled factor from a second module instead fails. Two distinct cap declarations with equal ceilings also remain distinct at both the field and the formal.

## Where the compiler checks the contract

[compiler.patch](compiler.patch) applies to the reconstructed [36220a4 inferred booter](../action-rebinding/README.md).

1. The parser records a concrete cap declaration. Name resolution binds the cap and its list of symbols. The compiler keeps each symbol's defining module, identity and kind in the existing action signature. A local variable can still be named cap.
2. The explicit local presentation keeps the selected method and receiver owner. The symbol checker compares the completed requirements of that method against the signature in its existing per-symbol pass. This includes transitive calls and the pre-2.0 family union. An installation surrounding construction cannot remove a receiver requirement.
3. A call through the typed field or formal uses the signature's entire ceiling. The usual call analysis discharges local installations and propagates outstanding requirements. Admission errors name the binding site and point back to the cap. Uncovered startup calls retain the existing supply diagnostic.
4. A cap declaration contributes no startup code. The existing lowerer invokes the same saved selection. No extra runtime dictionary, library adapter, customer rewrite or external checking step is involved.

**Limits.** This tests local concrete declarations, niladic UInt64 receivers, a fixed owner, value symbols, one typed field and one ordinary procedure parameter. The trial stops at 4:12 on export, 16:67 on a cap parameter in bill and 10:61 on a unary price field. These are coverage limits. The earlier NoHead client now parses its cap but still attempts to use that cap as Scale's abstract parent. Its stop moves from 6:5 to 7:15. The experiment does not address generic cap forwarding, knowhow migration, successive writes or the ordinary try limit. The trusted seed builds the private booter. There is no direct seed support claim or successor self-build.

## Historical comparison and measured cost

Both installed booters at 1259b0c and the inferred 36220a4 reference stop at 4:5 on Sample. Both installed tools run the earlier explicit lists. Removing just the effect-free receiver's list rejects at 20:5. The nominal version on the reference and trial accepts a missing inner factor under the ambient installation and prints 1150 twice. That version has abstract parents and no declared ceilings.

[measure.py](measure.py) links nine objects with the [regional reserve observer](../action-invocation-and-dispatch/reserve.c). Each run requested **24 bytes in two regional reservations**. The counts exclude stack and compiler workspace. Sizes use GNU size -A at the default width.

| Client | Lines | Object .text bytes |
|---|---:|---:|
| Installed explicit lists, each stage | 27 | 3827 |
| Reference with invocation signatures alone | 27 | 3827 |
| Nominal parents on reference and trial | 29 | 3827 |
| Proposed sample on trial | 29 | 3827 |
| Effect-free Scale | 29 | 3715 |
| Wider cap and two audit installations | 32 | 4099 |
| Wider cap plus audit read and addition | 32 | 4179 |

The compiler patch adds 101 lines and removes 11 across ten private files. The seed-built booter's .text grew from 130,319,573 to 130,414,725 bytes at the same settings. The section grew by 95,152 bytes. This excludes path-dependent diagnostic strings. The implementation stores ceiling entries in each written action recipe and tests membership by scanning that list for each required symbol. It adds no new traversal of receiver bodies.

## Replay

Start at the repository root with the matching installed pair, SDK and a free private build lane. [prepare.sh](prepare.sh) builds the private seed, prior inferred stages and candidate serially, comparing provider sources. [replay.sh](replay.sh) uses the resulting private tools without installing them. The generated clients, per-mode logs and observer traces remain under the chosen scratch directory.

```bash
set -eu
h=workloads/level-3/cap-admission
w=$(mktemp -d /ws/EvtWorks/cod-stages/cap-admission.XXXXXXXX)
bash "$h/prepare.sh" "$w"
bash "$h/replay.sh" "$w"
```

The replay covers **2,064 commands** across declaration checking, C provider generation and hosted execution. It includes 264 comparison commands, 381 for action rebinding, 879 for nested forwarding, 264 for three stops and 276 for action intermediates including the earlier NoHead stop. The harness checks the location and reason of each expected rejection and requires empty rejected provider directories. The nine linked observations are additional.
