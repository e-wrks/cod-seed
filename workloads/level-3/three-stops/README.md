# Three stops on one catalog

The private inferred compiler runs the [single-catalog client](Nested.cod). The client can leave both decisions open, keep a market, or keep a quote. Selecting a quote keeps its receiver. The last order reads the updated price of 119 even after the owner's backing moves.

The original sources reproduce [ThreeStops.md at f799a01](https://github.com/e-wrks/cod-effects/blob/f799a0113cfc4d7d1c4e3ef62bfa2d68aa3b72ec/papers/examples/ThreeStops.md) and its patch. The comparison follows [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7832379856) and [#72 at b8b12e3](https://github.com/e-wrks/cod-lang/blob/b8b12e3fb780b19a11cefe59448943179c8fdadb/design/ActionReceiverConstraints.md#which-decisions-can-wait-until-the-next-invocation). For the existing behaviors see v0.4.0 [Callable selection and storage](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage) and [Monad operation families](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Monad.md#operation-families).

## What each call fixes

| Last completed step | Entries so far | Remaining inputs for that selection |
|---|---|---|
| Construct | 1 | Market, tier, units |
| Choose market | 1 9 2 | Tier, units |
| Choose quote | 1 9 2 10 3 | Units |

The numbers 1, 2 and 3 mark stops. ReadMarket prints 9 and ReadTier prints 10. A second run marks Catalog with 11 and Rates with 12. It gives 1, then 1 9 11 2, then 1 9 11 2 10 12 3. No quote or fee ran at any stop. The direct client then calls the chosen quote without a join or fee and observes 119 and 1190. The full client uses imported bind and two explicit joins for live, one join for fixedMarket and none for fixedQuote. Each order prints its price, fee marker 40 and total.

All 16 initial and final code combinations matched. Each row below starts with home and standard, then orders ten units at the special tier. The home replacement rows finish in market zero. The other rows finish in market one.

| Edit | [Duplicated branch](__main__.cod) | Single catalog |
|---|---|---|
| Update the selected price to 119 | 551 / 751 / 1191 | 551 / 751 / 1191 |
| Replace home before market selection | 551 / 751 / 1191 | **551 / 551 / 751** |
| Replace home after market selection | 551 / 751 / 1191 | **551 / 751 / 1191** |
| Replace standard before quote selection | 551 / 751 / 751 | 551 / 751 / 751 |
| Replace standard after quote selection | 551 / 751 / 1191 | 551 / 751 / 1191 |

The duplicate branch can reproduce the early replacement by editing its home arm too. The single-catalog client only writes the field. The installed booters and the earlier inferred build still stop at 45:8 on the nested Catalog result even without a client. Fields alone and the shallower method pass.

## What changed privately

[base.sh](base.sh) reconstructs the inferred build from [b669a29](../nested-forwarding/README.md). [suite.py](suite.py) reuses its source conversion for generic declaration introducers and omitted incoming symbol lists. The explicit checked exceptions stay written. This is the only source adaptation for the proposed program. The checker and object backend see the two written joins. There is no generated replacement for the market branch. The public libraries and installed compilers stay unchanged.

[compiler.patch](compiler.patch) retains the remaining niladic action as a closed result type. Its signature site carries the next invocation's inferred needs. The field initializer compares the complete inner type and checks owner and access. A field read or return carries the checked delivery separately from the receiver selected at runtime. The stored representation keeps the existing locator and invocation tag. The controller comes from the checked owner.

For a join the receiver body already invokes the selected result. The plan now checks the second result's substituted type. When another selection remains, the call gets a two-word destination and returns the selection on success. The caller can keep it or use it as the next join input. A preliminary implementation ran the full expression but accepted a missing quantity when the client invoked only the first join, saved the result and later called it. It printed 0. The corrected direct path advances to the remaining demand too. All eight supply subsets for that client now agree. Market and tier alone suffice if the client stops before calling the saved quote.

Three distinct checked exceptions reach handlers 66, 67 and 68 on both staged and fully deferred calls. Each missing handler rejects at its own call, including a missing member of the joined set. The suite also removes the checked promise from the field or either level of the result. A different owner at construction rejects at 70:25.

Rates can fail during cleanup after preparing the standard quote. An out-of-bounds read in the deferred block reaches the UnhandledDeferError handler. The trace is **1 9 20 2 10 21 31 91 41 75 22 750**. The pending scalar stays 41. Calling the previous receipt still enters the 75 quote. With successful cleanup the new receipt and its later read both use 115. The joined failure skips the final price and fee.

## Costs and limits

The actual linked objects used the matching SDK, ordinary lexical width and the existing allocation and movement observers. Requests include the whole client. The direct row omits all joined order paths.

| Source | Lines | Object .text bytes | Regional requests | Requested bytes |
|---|---:|---:|---:|---:|
| Duplicated branch, before and after patch | 103 | 22211 | 20 | 411 |
| Single catalog through direct quote | 85 | 16551 | 12 | 219 |
| Single catalog and all orders | 94 | 24595 | 18 | 363 |
| All orders with forced growth | 96 | 25363 | 19 | 1048955 |

The full edit removes nine lines and saves two regional requests and 48 bytes. Client .text grows by 2,384 bytes. The private compiler adds 115,520 bytes of .text at the same build settings. Paths affect .rodata. Each of four growth cases at 32 and 64 regional bits observed one large move before the write to the selected target.

The comparison covers a local catalog, one receiver owner, two remaining niladic selections and a scalar final result. It leaves general capability substitution, deeper contracts, opaque publication and the historical explicit-list join limit open. The earlier two-layer cases retain their own profile stops.

[Scope.cod](Scope.cod) isolates a separate limit seen while testing failed publication. Supplying tier inside one try can leave an outer units supply unproved at a later call in another try. This also happens on an ordinary procedure without actions on both installations and both inferred builds. A fresh units supply at the second use passes. The publication pair installs all three inputs in the enclosing scope. The tests also repeat the split scopes with fresh units of 2 and observe 150 on the retained receipt.

## Replay

Run from the repository root with the installed 1259b0c pair, matching SDK and a free private build lane. The three builds run serially. Each compares the generated provider pair against the bootstrap. The scripts keep observations and build products in the supplied scratch directory.

```sh
set -eu
h=workloads/level-3/three-stops
w=$(mktemp -d /ws/EvtWorks/cod-stages/three-stops.XXXXXXXX)
bash "$h/prepare.sh" "$w"
python3 -B "$h/suite.py" "$w"
python3 -B "$h/previous.py" "$w"
python3 -B "$h/measure.py" "$w"
size -A "$w"/{fixed,trial}/build/bin/cod-booter
```

The suite runs the 31 original cases on three compilers, 88 trial cases and ten scope comparisons. Each uses declaration checking, provider generation and hosted execution. Rejections require a located diagnostic and an empty provider directory. The [prior suite](previous.py) adds 293 inferred cases, including recorded limits. Together these give **1,452 commands**. The 12 linked executions are separate. No successor self-build or installation.
