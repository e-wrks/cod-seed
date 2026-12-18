# Select an offer now and price it later

[Catalog.cod](Catalog.cod) preserves the [draft #72 caller at 660ce7d](https://github.com/e-wrks/cod-lang/blob/660ce7d05d288e28d3e7370e033d175751d85ae4/design/ActionReceiverConstraints.md#can-a-generic-helper-invoke-just-one-layer). [Inferred.cod](Inferred.cod) preserves the [installed comparison from #77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7839368328). The [acceptance cases](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7839905902) hold the receiver owner fixed throughout.

## Starting points

The two installed 1259b0c booters run the inferred composition of ReadTier and Offers with the imported bind. They print 238 and 150. Three separate limits remain visible. Adding the nested annotation to list stops at 32:5, adding the unused selectRate with the earlier effect lists stops at 21:17 and the draft cap declaration stops at 5:5. Explicitly discarding the inferred `list()` with `:void` stops at operand code 1 even with tier supplied. An unused named selection works.

The unchanged [430e2c7 private compiler](../fallback-entry/README.md) accepts Rate and Offers. The unused generic selector formal stops at 18:17. Removing the helper and calling list directly stops on the local binding at 28:5. Removing order and stopping immediately after that binding gives the same limit at 25:5. The concrete procedure takes Offers directly and branches on its two fields. It runs without passing a selector as an argument.

## Results from the private compiler

The draft runs unchanged. One generic `selectRate` calls the selector under M = SelectRate and returns the complete action under N = Price. The two calls use one owner. The selector and the chosen price have separate targets.

| Change to standard | Saved at two units | Fresh at two units |
| --- | ---: | ---: |
| Before both selections | 150 | 150 |
| Between selections | 238 | 150 |
| After both selections | 238 | 238 |

The saved selection still reads the original rate after it changes from 115 to 119. Ordering it again at three units gives 357. A forced move before the write preserves the result at both owner widths.

**Entry order.** The marked runs add print to both contracts. Assembly alone gives 1. One discarded selection gives 1, 10. Stopping after both selections without units gives 1, 10, 10. The full run gives 1, 10, 10, 119, 238, 75, 150. Doubling the invocation inside the helper gives four visits to the selector with no price entry before ordering. The installed control marks the ReadTier entry. The private control marks Offers itself.

**Coverage.** Omitting tier or supplying it too late fails even for an unused or discarded result. A selector always returning special still requires its public tier. Supplying tier during construction cannot admit Offers under an empty cap. Either uncovered order fails, including with a constant Rate. A helper that also enters the price before returning it needs units at that earlier call. Both a direct price invocation and a call through order detect the missing supply.

**Expiry.** [catalog.py](catalog.py) makes both layers use the same symbol. In the installed program selectAt composes the tier reader and the catalog. In the draft it accepts the selector as a parameter and calls selectRate. Both supply zero locally. Stopping after the selections succeeds. Later orders under two give 238 and 150. A restored three gives 357 and 225. Choosing one twice gives 150 and 150 under two. With neither outer supply the later bill fails at 44:1 in both programs. A separate control supplies only units inside selectAt. It still needs tier for selection and units again at the later orders.

**Agreement.** Changing only the helper's output to M fails on `offers()` at 20:12 even without a caller. Changing both occurrences of N to M and removing the extra binder gives a valid procedure. It rejects the original two applications at 34:20 and 36:20. Separate caps with equal ceilings give the same distinctions one line earlier. Presenting both layers under one cap works with either signature. An explicit reversal of the distinct caps fails even with equal ceilings. The two checking commands retain the independent later return error, incomplete status 8 and empty provider directory. Hosting stops at the first error.

**Reuse.** A second catalog returns a price under Freight and uses boxes. In either selection order, three boxes at seven and the two original orders give 21, 238, 150. Removing either boxes or units fails. The same compiled selector helper and order helper each have three call sites instead of two. The two added procedures are the new receiver methods.

## Representation and limits

The checker keeps a separate result contract on the existing action delivery edge. The generic input contributes both cap equations at the call. The argument and its named operand each provide a site for conditional demand. Each points to the selection supplying that role. A simple return only activates the outer requirement. The inner identity and symbol set travel with that particular receipt. A second call can substitute a different N. The executable still transfers the locator and tag through the ordinary two-word result destination, with the owner controller passed separately. The patch changes operand and symbol checking only.

The private profile covers a named local selector, two niladic layers, one shared receiver owner and a UInt64 price. It requires a separate available operand site for the second demand. Omitting the inner cap or adding a third layer stops at 18:17. An unselected extra owner stops at 19:42. The explicit discard change is limited to a checked niladic UInt64 action under a local cap or cap parameter. This comparison leaves general nesting, exported helpers, independent owners and a generic Monad contract open. The installed tools, public library, syntax and runtime are unchanged.

## Costs

The counts below are linked client observations on this host at default width. Text is the object’s `.text` section. Reservation totals exclude the separate movement runs.

| Client | Source lines | Text bytes | Reservations | Reserved bytes |
| --- | ---: | ---: | ---: | ---: |
| Installed concrete Offers parameter | 35 | 6,275 | 3 | 48 |
| Installed ReadTier and imported bind | 42 | 9,399 | 5 | 81 |
| Private concrete Offers parameter, both builds | 41 | 6,915 | 3 | 48 |
| Private generic selector | 42 | 6,627 | 3 | 48 |
| Private generic with Freight too | 61 | 9,811 | 5 | 88 |

The installed concrete client drops the tier receiver, composition and unused method. The private concrete client retains the method and changes the helper and its callers. The generic program has no generated specialization or application adapter. The two shared procedures occupy 382 and 254 bytes. The marked movement runs allocate one additional array and observe one large move each with 32-bit and 64-bit regional locators.

The private compiler’s executable `.text` grew by 132,384 bytes, from 130,692,853 to 130,825,237. This excludes diagnostic path strings in read-only data. The checker adds the supplying selection index to the cap argument variant and reuses the existing operand rows for the two demands. The compiled client carries no additional cap word.

## Replay

Run from the repository root on the bootstrap host with the preserved installation and SDK. Use an empty private directory on the serial build lane. Before starting the first build, `prepare.sh` writes `$trial/preserve` with hashes of the seed, both booters, both static archives and the 45 shared library files. Use a fresh directory for each run so the original snapshot stays intact.

```sh
trial=$(mktemp -d /ws/EvtWorks/cod-stages/nested-caps.XXXXXXXX)
bash workloads/level-3/nested-caps/prepare.sh "$trial"
bash workloads/level-3/nested-caps/replay.sh "$trial"
```

The build retains the previous compiler under `candidate` and applies [compiler.patch](compiler.patch) only under `develop`. [check.py](check.py) uses the same source for declaration checking, C provider emission and hosted execution. Rejected clients must leave an empty provider directory. The results directories retain each generated caller and its three logs. [costs.py](costs.py) links the clients with the existing reservation and movement observers. The prior suites cover scalar invocation, cap agreement, forwarding, admission and callback entry. The last check verifies the installed hashes.

The verified replay covered 3,345 commands, with 1,115 logs per mode, plus 14 linked executions. The catalog suites contributed 123 + 123 installed, 18 on the previous private stage and 228 on the new one. The prior suites contributed 483 + 891 + 804 + 267 + 408. All 50 installation hashes matched.
