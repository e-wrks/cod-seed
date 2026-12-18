# One scorer, two adjustments per report

The private driver executes the selected Inspect action under **Rated**. Each invocation prints one 19 before the reporter prints its score. The observed trace is

```text
19 5226  19 5519  19 5621  19 5820
```

[Rated.cod](Rated.cod) and [Ordinary.cod](Ordinary.cod) are the literal [#77 callers](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7849713540). The comparison tests [v0.5.0 Calls, Head prerequisites and implementation environments](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#head-prerequisites-and-implementation-environments) and [owners bound at action invocation](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#owners-bound-at-action-invocation).

**One source adaptation for the action.** The literal declaration `cap Rated { using @print, using @adjust }` stops at 21:11 in both private readers. [The test generator](scorers.py) changes only line 21 to `cap Rated with (@print,@adjust);`. Before the patch this version stops at 29:92 on the formal, even without a call, and at 31:92 in the direct local variant. The installed 1259b0c pair runs the ordinary source unchanged and stops at 12:5 on both action versions. The private ordinary control changes its declaration introducers to ∀. No application adapter, new parser or installation is involved.

## Observations

The table leaves out the four 19 markers that the tests require in order.

| Installations | Installed ordinary procedure | Private action |
| --- | --- | --- |
| Customer 13 then 3, second score under 7 | 5226 / 5519 / 5521 / 5720 | 5226 / 5519 / 5621 / 5820 |
| Omit customer 3 | 5226 / 5519 / 5531 / 5720 | 5226 / 5519 / 5631 / 5820 |
| Omit local 7 | 5226 / 5525 / 5521 / 5716 | 5226 / 5525 / 5621 / 5816 |

The customer presents one receiver before installing 13. The first report visits a shared-owner receipt and then a split-owner receipt after both parser scratch regions have closed. The receiver bias changes from 0 to 100. Edits to the source and tree remain visible on the second report in reverse order. Reading the customer's adjustment after each report without 3 gives 13 both times. The reporter can supply both calls itself. Installing 11 then 7 gives 5224 / 5519 / 5629 / 5820.

[Verification](verify_rated.py) distinguishes three obligations.

* **Presentation.** Drop either symbol from Rated and install 13 before selecting the action. The action rejects at 40:5, with the declaration at 21:1, including when unused. The command already supplies print. Moving the adjustment supply into Inspect itself permits a ceiling with print alone and gives 5226 / 5525 / 5631 / 5826.
* **Invocation.** A method that neither prints nor reads the adjustment still needs the public ceiling at each call. Without 13 the first call lacks a supply, even with 7 for the second. With the silent method this fails at 57:1 on entry to exercise. Expiring the first supply before the second call also fails. Keeping only the second call under 7 works. Removing both invocations while still passing the action through report needs no adjustment. Silent scores with the full supplies are 5213 / 5512 / 5618 / 5813.
* **Delivery.** Distinct local caps with equal lists fail at both report arguments, including reversed symbol order, a silent method and a reporter with no invocations. The active example reports 53:12 and 58:12. The original cap works with private owner renamings, explicit owner positions, reordered labels, both receipt orders, all-shared and all-split inputs. A wrong owner at just one use fails there at 32:39 or 34:40.

Checking and provider generation retain independent bad returns after admission, cap mismatch and owner errors. For example, the cold admission case includes 44:33. The latter two error classes retain incomplete status. Hosting can stop at the bad return before checking admission. An existing diagnostic limit also remains when a missing invocation supply and an independent bad return occur together. The return at 58:33 prevents startup composition. The missing supply is tested independently. All rejected provider directories must be empty.

## Compiler boundary

[The private patch](compiler.patch) changes three CoD files. The previous name check required an empty cap on a scoped view. Closed value recipes did not retain an incoming list for this view, and the formal comparison excluded every nonempty actual.

The driver now uses the existing invocation environment representation for a nonempty local cap. The declaration supplies one header and two resolved symbol entries for Rated. Operand checking interns the set and makes it available to the scoped local and formal. A missing list cannot stand for a written nonempty ceiling. Passing the action checks the nominal head, module, retained set and invocation correspondence. The existing family check compares Inspect's actual needs to the cap. Each checked invocation independently demands the formal's set, using the supply live at that expression. The receiver, entry and fixed G remain separate from the per-call owners S and N.

This covers the local readonly two-component view and UInt64 result. The general member spelling, wider installation of procedure symbols, new field or export profiles and changes to dispatch are outside this trial. The earlier [print comparison](../print-ceiling/README.md) retains its original reader and evidence. Its nonempty view-formal control now runs with print alone.

## Costs and replay

[Linked observations](entries.py) use the original regional reservation counter. The marked program adds independent native visits for selection, parser entry and cleanup, report entry and receiver entry. It records one selection, two completed parses, two reports and four scorer visits. Forcing growth of g, s, n and t between reports produced four observed moves at each regional width, 32 and 64. The score trace stayed fixed. Lexical pointer width stayed at its default.

| Uninstrumented client | Lines | Procedure symbols | Object .text bytes | Regional requests / bytes |
| --- | ---: | ---: | ---: | ---: |
| Previous empty-cap report, both drivers | 54 | 207 | 559,419 | 9 / 330 |
| Ordinary procedure, private declaration spelling | 51 | 207 | 558,027 | 8 / 322 |
| Local action, supplies scoped around each pair | 51 | 206 | 559,595 | 9 / 330 |
| Rated through report | 59 | 207 | 559,995 | 9 / 330 |
| Silent Inspect under Rated | 58 | 207 | 559,851 | 9 / 330 |

The rated reporter adds 400 text bytes and one procedure over the direct local variant. The compiler driver object's .text grows from 131,347,599 to 131,391,775 bytes (+44,176). There is no lowering or runtime patch.

From the primary checkout use Git history, the pinned SDK, preserved installation, matching libraries and native archives. Run on the serial private build lane.

```sh
d=workloads/level-3/rated-scorer
trial=$(mktemp -d /ws/EvtWorks/cod-stages/rated-scorer.XXXXXXXX)
bash "$d/prepare.sh" "$trial"
bash "$d/replay.sh" "$trial"
```

[Preparation](prepare.sh) snapshots the installation before building [a60d162](https://github.com/e-wrks/cod-seed/tree/a60d162514f9a0ca82836dfddfb29079019f8edd/workloads/level-3/print-ceiling) and the changed driver with one private seed. Both compare generated C providers against the preserved build inputs. [Replay](replay.sh) prints the input and log directories and verifies the 50 original hashes. Set `JOBS=1` for serial client checks.

The replay matched 444 sources in each of three modes, for **1,332 commands**. These cover 20 installed and prior controls, 71 current scorer cases, 180 earlier output, Stamp and report checks, and 173 handler and trace cases. All 197 rejected provider directories were empty. The nine object links and observer setup commands are separate.
