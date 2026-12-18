# A live order with one declared cap

[Checkout.cod](Checkout.cod) and [Join.cod](Join.cod) are the two [original #77 programs](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7840609348). This private [comparison](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7841251149) tests [draft #72 at 87dd884](https://github.com/e-wrks/cod-lang/blob/87dd884b79fd6aacfc7fccca0bd8d647dc8988ed/design/ActionReceiverConstraints.md#what-does-a-live-order-promise). The installed control uses [v0.4.0 Monad, Operation families](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Monad.md#operation-families).

## Where the previous compilers stopped

Both installed 1259b0c stages run the library join, including the inferred live local and a charge formal with both inputs. The declaration of the alternative nested field with the earlier lists prints seven when followed by that single print. Calling self.offers stops at 28:21. Reading it into a current local first stops at 28:22. Checkout with a concrete Offers reference and a copy of the seller's two branches runs. The draft cap spelling stops at 5:5.

The unchanged [7b7f192 stage](../nested-caps/README.md) accepts the field declaration and the concrete alternative. Isolating each attempted use gives these first limits in checking, provider generation and execution.

| Input | First stop |
| --- | --- |
| Build the field without declaring the method | 37:22 at construction |
| Pass self.offers to selectRate in the method alone or full client | 30:32 on the field read |
| Invoke self.offers directly | 30:21 |
| Read it into a local first | 30:22 |
| Six-line helper with either cap fixed or both fixed, no client | 3:17 on the formal |

The last control passes with both cap parameters generic. [orders_live.py](orders_live.py) generates it separately. Checkout keeps the generic selectRate signature and body.

## Native results

The private compiler runs the draft verbatim. Checkout stores one selector, passes the field to the unchanged generic selectRate and passes its result to order. Invoice is an explicit admission and invocation contract. All the following results come from native clients.

| Seller policy | Installed join | Private selector field | Copied policy in either client |
| --- | --- | --- | --- |
| Standard on zero | 230 238 150 225 357 | 230 238 150 225 357 | 230 238 150 225 357 |
| Standard on one | 150 150 150 225 225 | 150 150 150 225 225 | 230 150 150 225 225 |

The reversal edits only the seller's test. The concrete receiver consults the original fields using its own test. It charges 230 on the first live order even though the seller would now select special.

**Entry order.** Both join and the private selector field print `1 10 10 115 230 119 238 10 75 150 10 75 225 119 357` with print added to the marked contracts. Construction alone gives 1. Saving invokes only the selector and adds 10. Three live calls each select and then enter one price. Two saved calls go directly to the first price. The trace therefore contains four selector entries and five price entries. Replacing standard and writing 119 into the original receiver preserves the saved target. The same trace survives a large observed move between those writes at each regional width.

**Replacement.** Switching the field to a second selector target with the same method and restoring it gives 230, 150, 230. A different seller method chooses the special price of 31 over a standard price of 75. With either a local selection or a field as the source, replacing and restoring gives 230, 62, 238, 238, 74, 238. The old selector and price still see the original rate at 119. The second saved price sees 37 after restoration. These observations survived moves with both 32-bit and 64-bit regional locators.

**Admission.** Dropping tier or units from Invoice rejects the unused presentation under both supplies. The check still rejects when the seller and rate have constant bodies under the original caps. Supplying tier inside Checkout admits a fresh Price presentation. Under two units the two local tiers yield 230 and 150. The outer tier is restored. Price still needs units. Retaining Invoice on that implementation still requires both public supplies.

**Invocation.** Both `live()` and `order(live)` reject a missing or expired tier or quantity. Adding just audit to Invoice leaves construction cold. Invoking through either spelling now needs audit, even if unused. Supplying seven gives 230. Having Checkout read and add the supplied audit gives 237. The historical lists behave differently. With audit added only to the list, direct join gives 230 without audit even with a named join receiver. A charge formal with that list rejects at 42:1 without audit and gives 230 with it. Reading audit in the rate needs the supply and gives 237. The separate installed copy and field attempts stop at operand code 2 with all supplies present.

## What changed in the private checker

The two local cap identities come from the field's resolved signature. The existing result edge retains the price cap and its own symbol set. The checked field read supplies the second operand site for the existing call-local cap equations. The generic helper invokes under SelectRate and delivers a Price. The second call requires that price's ceiling. The two obligations reach Checkout through ordinary uses and local installations. The declared Invoice bounds the resulting method and governs its clients.

Construction and replacement compare both layers independently and require the same placement. The stored words still identify a locator and an executable tag. A nominal input uses its checked local entry. A field input copies the selected pair. No receiver is invoked to establish compatibility. Changing just the outer identity, just the inner identity or both rejects initialization and unread replacement even with identical symbol lists. Both standalone modes report the incompatible input and an independent later return mismatch with incomplete status 8. Hosting stops on the input. A selector from another region fails the owner check.

This patch covers one local typed selector field, two niladic layers, one shared owner and a UInt64 price. The fixed-formal control still stops at 3:17. This comparison leaves generic fixed-formal support, cap inference and a general signature for join open. It changes no library, runtime, syntax, public interface or installation.

## Costs

The two installed stages agree. The concrete controls retain the seller and the saved-order path, then copy the seller policy into Checkout. Each replaces the join or selector field with direct knowledge of standard and special. Source lines include declarations and blank lines. Text is the emitted client object's `.text` section. The reservation observer excludes the movement stress array in these unstressed runs.

| Client | Lines | Text bytes | Regional requests | Bytes requested |
| --- | ---: | ---: | ---: | ---: |
| Installed join | 46 | 11,639 | 6 | 97 |
| Installed concrete field | 54 | 12,167 | 6 | 85 |
| Private concrete field, before and after | 55 | 9,699 | 4 | 52 |
| Private nested field | 55 | 8,755 | 4 | 64 |

In the private comparison the two-word field uses 12 more bytes than a single regional reference at the default width. One selectRate body has two direct call sites and one order body has six. On this host the private compiler's executable text grew by 93,728 bytes, from 130,825,237 to 130,918,965. This excludes diagnostic path strings in read-only data.

## Replay

Use the bootstrap host, the preserved installation and SDK, and an empty directory on the serial build lane. From the repository root run

```sh
trial=$(mktemp -d /ws/EvtWorks/cod-stages/joined-cap.XXXXXXXX)
bash workloads/level-3/joined-cap/prepare.sh "$trial"
bash workloads/level-3/joined-cap/replay.sh "$trial"
```

The parent setup captures the installation hashes before the builds. The previous private compiler is under `develop`. The comparison applies [compiler.patch](compiler.patch) only under `final`. [check.py](check.py) checks the same submitted text in declaration, provider and hosted modes and requires empty provider directories on failures. The generated clients and logs are under the printed result paths. [costs.py](costs.py) links the native objects to the reservation and movement observers. [previous.py](previous.py) reuses earlier cap and rebinding checks.

The verified run produced 640 logs per mode, 1,920 commands total. The live-order comparisons account for 666. Prior selector, scalar invocation, admission and rebinding comparisons account for 492, 483, 186 and 93 respectively. The 26 separate linked executions include 14 with an observed large move. All 50 installed hashes matched.
