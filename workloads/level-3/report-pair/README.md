# One report, two fresh invocations

The private driver runs [Report.cod](Report.cod) unchanged. It prints **5213, 5512, 5618, 5813**. Both parse sessions have ended when the first report starts. The same scorer visits a shared receipt and a split receipt, then revisits them in reverse order after edits to the receiver, source and tree.

[Report.cod](Report.cod) and [Ordinary.cod](Ordinary.cod) are the two literal [#77 inputs](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7848127945). This comparison tests the proposal in [v0.5.0 Calls, Owners bound at action invocation](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#owners-bound-at-action-invocation).

| Report | Receipt | S,N | Byte | Saved end | Live tree end | Bias | Answer |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| First | a | t,t | 52 | 1 | 3 | 0 | 5213 |
| First | b | s,n | 55 | 1 | 2 | 0 | 5512 |
| Second | b | s,n | 55 | 1 | 8 | 100 | 5618 |
| Second | a | t,t | 57 | 1 | 3 | 100 | 5813 |

The two calls inside report bind S,N to A,B and C,D respectively. G identifies the receiver throughout that report. Each row computes `bias + byte * 100 + saved * 10 + live`.

## Replay

Use the primary checkout, the preserved 1259b0c pair and matching libraries, native archives, pinned SDK and Git history. On the serial private build lane run from the repository root

```sh
d=workloads/level-3/report-pair
trial=$(mktemp -d /ws/EvtWorks/cod-stages/report-pair.XXXXXXXX)
bash "$d/prepare.sh" "$trial"
bash "$d/replay.sh" "$trial"
```

[Preparation](prepare.sh) snapshots the installation before building the [0d4c6cb private profile](../split-receipt/README.md) and the patched driver with the same private seed. Both builds compare generated C providers with the installation. [Replay](replay.sh) prints its input and log directories. Set `JOBS=1` for serial client checks.

## What changed

* The installed pair runs Ordinary.cod and gives 5213, 5512, 5518, 5713. Its score has no receiver bias. Reusing A,B for both views fails at 41:5 on split data and works when all four targets are in t. The proposed caller stops on ∀ at 11:5.
* The [previous driver](previous.py) runs that ordinary client with three declaration introducers changed to ∀. It also runs the direct local action with the bias. Passing it through the proposed formal stops on Ordinary at 27:92, even without a caller. Switching to an abstract type and adding membership reaches a separate formal limit at 27:5. A narrower one-owner local selection stops at 29:5.
* The [private patch](compiler.patch) admits the empty local cap on an ordinary procedure's action parameter. It retains the formal's own view type and invocation binders on the checked use. The existing scoped contract comparison checks the component roles at argument delivery. A repeated role can serve a matching repeated-role contract. It cannot substitute for two independent roles.
* Each call borrows its actual view and solves the public roles at that expression. The public declaration governs explicit order and labels. The receiver method may privately list N before S or rename both. The [comparisons](check.py) also change the outer placements, rename the local contract independently and rotate the formal's public slots together with their arguments.

There is one emitted report procedure. Its scorer uses the existing locator and entry tag with a separate controller for G. The selected method receives each lexical view with its own owner information. This path uses no source adapter, generated report copies, new runtime transport or library edit. The comparison stays within one readonly view of two owner components, a UInt64 answer and a local empty cap. It adds no field or returned-action protocol.

## Decisive refusals

Matching the receiver method and the actual local selection on Parsed[S,S] succeeds on its own with shared receipts. Passing that selection to the original report fails at **48:12** and **52:12** even when all four targets are in t. Narrowing the two outer view formals to the same A,B still cannot change the promised independence inside score. A distinct empty cap fails at its argument as well.

With valid explicit positions at the other site, using C,D on the first receipt fails at 30:39 and using A,B on the second fails at 31:40. The disagreement survives all-shared data. Private labels U,V cannot name the public slots. For the paired negative controls declaration checking and provider generation recover the independent bad return with incomplete status 8. Hosting can stop at the first failure. Rejected provider directories stay empty.

## Output and cap evidence

The exact scorer reads no symbol. Removing the print selection while retaining report's prints fails at 30:12. Removing the prints as well leaves the same four scorer entries and no output. Adding a scalar requirement to the scorer rejects its presentation under Ordinary at 38:5 even with the fee installed by the caller. An installation inside the method gives 5216, 5515, 5621, 5816.

For a separately observable immediate requirement, only the reporter adds @extra to the printed numbers. Missing or expired @extra rejects. Installing 1 for the first report and restoring 9 for the second gives **5214, 5513, 5627, 5822** with the same empty-cap scorer.

The command supplies builtin print. As in the [earlier handler comparison](../cap-handler/README.md), inserting a builtin print in the receiver itself also runs under Ordinary. This path cannot establish general procedure-symbol ceiling enforcement. The additional tests preserve three limits on a user-declared output procedure. Inline installation stops at 49:12, named installation at 50:5, and a value-returning decorator at 31:26 in the checking modes or 31:19 in hosting. These variants provide no positive evidence for custom print dispatch.

## Entries, movement and costs

The [linked observations](entries.py) mark preparation with 1, parse and cleanup with 10 and 11, report with 15, and the two scorer methods with 20 and 21. Preparation alone gives 1. After two parses and cleanups, the exact schedule gives two repetitions of 15, 20, 20. Selecting another receiver at the same entry with bias 9 gives 5527, 5722 between the original reports, including when that receiver lives in a separate owner. A different method adds 1000 and gives **6527, 6722** at entries 21, 21. Returning to the original receiver gives 5618, 5813.

Growth between reports forced four observed backing moves in each linked run at 32- and 64-bit regional widths. The source, tree, shared store and scorer owner all moved before subsequent edits and reads. Both the original schedule and the two-entry schedule preserved the expected answers.

| Uninstrumented client including pcl | Lines | Procedures | Object .text bytes | Regional requests | Requested bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| Ordinary report with migrated introducers | 46 | 207 | 557,403 | 8 | 322 |
| Direct local selection | 49 | 206 | 558,763 | 9 | 330 |
| Declared report, inferred or explicit inner calls | 54 | 207 | 559,419 | 9 | 330 |
| Two receivers at one entry | 57 | 207 | 560,411 | 10 | 338 |
| Two receivers at different entries | 62 | 208 | 561,643 | 10 | 338 |

Passing the selection through report costs 656 bytes of object text over direct local calls, with unchanged regional reservations. The second method adds one procedure. The private driver object's .text grew by 29,920 bytes from 131,300,383 to 131,330,303. The patch changes two compiler files.

The replay runs 190 inputs in three modes for 570 commands, plus 16 linked clients. This includes the prior split-receipt and two-formals checks. All 50 installation hashes are verified at the end.
