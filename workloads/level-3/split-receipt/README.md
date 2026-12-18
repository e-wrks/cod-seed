# Score a receipt after parser scratch closes

The parser consumes one byte. It saves the end offset as 1 and lends the source and tree. Its deferred write changes the tree end to 2 before returning. The scorer lives in G and has only a bias. The selected action must accept a new source owner S and tree owner N every time it runs.

These are the two [#77 inputs](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7847383955) for the [v0.5.0 proposal in Calls § Owners bound at action invocation](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#owners-bound-at-action-invocation). [Ordinary.cod](Ordinary.cod) preserves the installed spelling. [Scorer.cod](Scorer.cod) uses the proposed action and a local empty cap. The client computes `bias + byte * 100 + saved * 10 + tree.past`.

| Observation | Byte | Saved | Tree end | Score |
| --- | ---: | ---: | ---: | ---: |
| First read after return | 52 | 1 | 2 | 5212 |
| Source edit | 55 | 1 | 2 | 5512 |
| Tree edit | 55 | 1 | 8 | 5518 |

## Reproduce

Use the primary Linux checkout with the preserved 1259b0c pair and matching libraries, native archives, SDK and repository history. Reserve one serial private lane. From the repository root run

```sh
d=workloads/level-3/split-receipt
trial=$(mktemp -d /ws/EvtWorks/cod-stages/split-receipt.XXXXXXXX)
bash "$d/prepare.sh" "$trial"
bash "$d/replay.sh" "$trial"
```

[Preparation](prepare.sh) snapshots the installation before building the [previous private driver](../two-formals/README.md) and a patched copy with the same staged seed. Each driver build compares its generated C providers with the retained installation. The scripts print their result directories. Use `JOBS=1` for serial client checks.

## Where support starts

| Compiler | Ordinary | Selected scorer |
| --- | --- | --- |
| Installed 1259b0c, both stages | Exact historical input runs | Stops at the first ∀ at 11:5. Reverting to historical clauses and using an abstract parent reaches 29:24, read code 20. |
| Private 3ed5d52 | Runs after changing the two declaration introducers to ∀ | Rejects Ordinary at 29:92, including without an invocation. Changing cap to type and adding the corresponding parent on Inspect runs. |
| This private trial | Same two declaration edits | Scorer.cod runs verbatim. No parent, adapter, generated specialization or library edits. |

The previous abstract-parent control already bound independent invocation owners and checked the method permutation. The [private patch](compiler.patch) lets a local action declare an empty cap together with this invocation signature. Resolution keeps that use distinct from a field, formal, nested action or procedure result. Agreement admits one readonly view with two public owner roles and a UInt64 answer in this comparison.

The public order is S,N. The method declares G,N,S. The existing owner equations match roles by the source and tree components. Checking the selection precedes all calls. A method that requires the same owner twice, fixes the second owner to G, or needs more authority fails there. An actual pair can still share one region. Explicit arguments refer to the public binders even when the method uses different names. The receiver's empty ceiling also holds when unused. A surrounding fee supply cannot admit an uncovered read. A supply inside the method works.

## Which targets survive

[The two-receipt caller](inputs.py) uses one selection. It keeps both receipts live, increases the receiver bias by 100 between parses, and alternates reads while changing different fields. Shared then split and split then shared both give **5212, 5312, 5612, 5316, 5816, 5618**. The ordinary version has no bias and gives **5212, 5212, 5512, 5216, 5716, 5518**. An additional [16-case comparison](layouts.py) places each of the four independent targets in either of two regions, one of which holds the scorer.

The existing view transport carries the selected locators and the live owner controllers. The scalar slots preserve the offsets. No lowering or runtime patch is involved. A linked observer forces backing moves after both parses and before further updates, separately for 32- and 64-bit regional offsets. It sees four large moves in each order at each width. Separate runs move just the receiver, source or tree. The scorer still reads the expected targets.

## Rejections and limits

| Case | First diagnostic |
| --- | --- |
| Method constrained to S,S, even when never invoked or used only on a shared store | 29:5, code 2 |
| Method constrained to S,G or demanding allocation authority in N | 29:5, code 2 |
| Wrong placement for the selected receiver | 30:5, code 5 |
| Public arguments n,s on a split receipt in s,n | 35:38, code 6 |
| Producer promising Parsed[N,S] but delivering source from S, even for a shared client | 18:14, code 5 |
| Producer lending a tree from scratch | 19:31, code 5 |

The binding and component failures retain their original sites for the existing independent diagnostic walk. The [negative comparisons](check.py) append a bad return in a later function. Declaration checking and provider generation retain both errors with incomplete status 8. Hosting can stop at the first. Rejected provider directories must be empty.

The historical [Context factory](../bind-lifetime/Probe.cod) is a separate declaration control. Its prefix with historical introducers stops at 12:28 on the installed tools. The private drivers already accept the prefix with ∀. The tested parser keeps its session inside parse. A separate attempt to bind `ref cursor = root` before parsing stops at the alias declaration, code 1 at 29:5 in the ordinary client or 35:5 in the action client. This experiment establishes mutation and relocation through the original targets. It does not establish that additional rebind path.

## Observed costs

[Observer clients](observe_receipts.py) record 1 after preparing the selection, 10 on parser entry, 11 after its deferred write and 20 on scoring. The idle caller sees 1 alone. The exact schedule with markers gives 1, 10, 11, 20, 20, 20. Keeping two results gives one selection, two parser entries, two cleanups and six scores. Marker calls are separate from the uninstrumented costs below.

| Unmarked client, including pcl | CoD lines | Object .text bytes | Regional requests | Requested bytes |
| --- | ---: | ---: | ---: | ---: |
| Ordinary with migrated introducers | 35 | 553,995 | 4 | 161 |
| Abstract parent and matching membership | 41 | 555,291 | 5 | 169 |
| Exact cap | 41 | 555,291 | 5 | 169 |
| Two receipts with the same action | 51 | 559,083 | 9 | 330 |

The action client adds six lines and one eight-byte receiver reservation over ordinary scoring. The abstract-parent control requires changing the cap declaration and adding the parent. The cap client needs neither change. Their native procedure sizes and reservation totals agree.

The patch changes two private compiler files. On this host the driver object's .text grew from 131,280,543 to 131,300,383 bytes, a difference of 19,840. The trial adds no runtime storage or calls over the existing parent-based path.

[Replay](replay.sh) covers the installation, previous compiler, exact inputs, adversarial variants, four owner positions and the prior [two-formal](../two-formals/README.md) controls. It runs 155 inputs through declarations, provider generation and hosting, 465 commands in total. The 17 linked runs are counted separately. The final step verifies all 50 installation hashes.
