# Can one charge enter the saved invoice twice?

[Estimate.cod](Estimate.cod) and [Invoice.cod](Invoice.cod) reproduce the two complete callers in [#77, estimate](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7837126959) and [#77, original invoice](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7836576373). The proposed contract is [draft #72 at 8618cbe, Can a composite call the same helper again?](https://github.com/e-wrks/cod-lang/blob/8618cbee90f95f47cd8efdf3654b9d1a312b832e/design/ActionReceiverConstraints.md#can-a-composite-call-the-same-helper-again) with [Calls, Invocation through a cap parameter](https://github.com/e-wrks/cod-lang/blob/8618cbee90f95f47cd8efdf3654b9d1a312b832e/spec/Calls.md#head-prerequisites-and-implementation-environments).

The loop saves the previous cart head and a product in each new Bundle. After two iterations the client saves the invoice and replaces the cart head. Both products still belong to the live shop. The rate edits change what the saved selection will charge.

## What each call observes

At depth two the included subtree sees two and three units. The final leaf sees the quantity at the invoice call. With rates 7 and 11 the invoice therefore charges 14 + 33 + 11 times that quantity. With rates 13 and 17 it charges 26 + 51 + 17 times the quantity.

| Invocation | Leaf quantities | Before edits | After edits |
| --- | --- | ---: | ---: |
| Estimate's first visit | 2, 3, 3 | 80 | 128 |
| Estimate's second visit | 2, 3, 5 | 102 | 162 |
| Uncovered visit with eleven from the customer | 2, 3, 11 | 168 | 264 |

| Local quantities | Fresh Ordinary | Fresh Price invoked under eleven | After edits |
| --- | --- | ---: | ---: |
| Three then five | 182 then 290 | 182 | 290 |
| Five established before the inner scope of three | 182 then 290 | 182 | 290 |
| Only five on the second call | Reject | 270 | 426 |
| Only three on the first call | Reject | 248 | 392 |
| Neither | Reject | 336 | 528 |

## Native result on 216b763

Both proposed inputs ran unchanged on the [cap invocation booter](../cap-invocation/README.md). Reentry needed no additional compiler patch, specialization or source adapter. The same charge receives the empty Ordinary presentation in demo and Price when Estimate and Bundle call it. The checker can discharge the Price obligation at each of those calls independently. The receiver's remaining requirements determine whether presenting it as Ordinary is valid. Calling the result as Price still requires the full published ceiling.

* Remove either local supply and the fresh Ordinary binding fails even when eleven is installed before construction and the caller stops after marker 1. The diagnostic points to the action binding at 62:5 and the declaration at 4:1 in those two cases. The same admission test on an unused Bundle fails at 34:5 until the fixed quantity covers both children.
* A fresh Price binding can be stored without a customer quantity. Calling it with a missing or expired quantity fails even when the body supplies both uses. Covering only the first or only the second outer call also fails. With only the second local supply, eleven outside and a temporary nine give 270, 248, 270 before edits. The final call gives 426.
* On the original invoice the visits under five, nine and restored five give 102, 146, 102. After the edits, the saved invoice gives 162 and the replacement gives 119. Using the invoice for both children of the replacement gives 290. Extending the fixed quantity over both children changes the first three totals to 69 each.
* Reading the new cart head for Estimate gives 132 then 204. Starting the loop with the other product gives 198 then 306. Calling charge on the first product next to the ordinary estimate under eleven gives 77 and 182 before the edits and 143 and 290 after, in either written order.

[bundles.py](bundles.py) checks depths 0, 1, 2, 3, 4, 8, 16, 32 and 64, both with and without a leaf trace. A further program calls the same demo at depths 2, 0, 3, 1, 64 and 2. At depths 0, 2 and 64 a second trace marks charge, Estimate and Bundle with 90, 91 and 92. Assembly and replacement alone print only marker 1. At depth two each estimate enters charge eleven times, once for Estimate and five times for each subtree. The two calls of Estimate each enter six leaves. These are bounded observations. The comparison establishes no stack guarantee at arbitrary depth.

## Reuse and measured cost

[measure.py](measure.py) uses GNU size on the client object and checks direct calls with nm and objdump. The concrete comparison binds charge to Price and, for Estimate, adds a separate one-line helper accepting Ordinary. The private compiler at c5b4b2b runs these concrete controls but stops on the generic invocation inside charge at 10:12 for Invoice and 11:12 for Estimate.

| Object at depth two | Source lines | Local procedures | .text bytes | Shop reservations |
| --- | ---: | ---: | ---: | ---: |
| Installed Invoice | 62 | 5 | 10,107 | 6 for 152 bytes |
| Private Invoice, concrete or generic | 63 | 5 | 10,107 | 6 for 152 bytes |
| Installed Estimate, outer calls direct | 67 | 6 | 10,859 | 7 for 168 bytes |
| Private Estimate, separate helpers | 70 | 7 | 11,467 | 7 for 168 bytes |
| Private Estimate, generic | 69 | 6 | 11,211 | 7 for 168 bytes |

In Estimate, all six direct call sites target one 254-byte charge. The concrete variant has two 254-byte helpers with four and two sites respectively. The shared procedure saves 256 bytes including alignment. Invoice has seven sites to one charge in either private variant.

Before invocation each new layer adds a single 40-byte reservation. At depth 64 Estimate assembly including the replacement takes 69 requests for 2,648 bytes. Twelve linked growth runs force a large backing move between the initial calls and the price writes. They check the saved invoice, the repeated subtree, both placements of five and each missing local supply with eleven outside, using 32- and 64-bit Shop backing. The [movement observer](../fixity-expressions/observe_move.c) forces a distinct backing address. The growth allocation is excluded from the table.

The private input still needs a named factory result and a typed field for the loop. Removing the result binding stops at 33:5 with code 186. Using a local action accumulator stops at 45:9 with code 7. No work on overloads, export, knowhow, transfer or field repair is included.

## Historical controls

The two installed 1259b0c stages stop on the proposed cap declaration at 4:5. [bundles.py](bundles.py) separately reconstructs [the historical program](https://github.com/e-wrks/cod-effects/blob/31ee43905926982bec0b4a08e5a675ea45d45160/papers/examples/BundledOrders.md#running-the-example) under [v0.4.0 Calls, Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#incoming-bindings-and-checked-departures). It uses the original declaration introducer, explicit units lists for Product, Bundle and Price, and one concrete charge. For Estimate, the outer calls use test directly. Both stages agree on the table. The installed comparison reports the uncovered empty method at 36:1 under ambient eleven even if unused. A missing supply at startup can mask that diagnostic.

A separate helper accepting the empty list stops at 65:19. Returning next without a named selection stops at 32:5. Replacing the cart field by a local action initialized from the same product stops at 44:9. These are independent changes to the historical source.

## Independent replay

Use the installed 1259b0c pair, matching SDK and GNU binutils on a free private build lane. From the repository root run

```bash
set -eu
h=workloads/level-3/cap-reentry
w=$(mktemp -d /ws/EvtWorks/cod-stages/cap-reentry.XXXXXXXX)
bash "$h/../cap-invocation/prepare.sh" "$w"
bash "$h/replay.sh" "$w"
```

The replay checks 2,256 commands and 24 linked executions. It covers 906 installed commands, 18 reference and concrete comparisons, 543 private commands and the 789 earlier two-charge checks. Each source is checked for declarations, provider output and hosted behavior. Rejected programs leave the provider directory empty.

The scratch directory retains generated clients, per-command diagnostics, provider directories, object files and linked traces for inspection. Builds are serial and compare both provider sources. No successor self-build or installation is involved.
