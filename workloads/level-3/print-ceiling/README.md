# Which action needs standard output?

[Check.cod](Check.cod) returns 41 and prints 19 inside the receiver. The private compiler rejects the empty-cap presentation at **12:5**, with the declaration at **2:1**, even when the caller never invokes the action. Move the print into the caller after the read and it prints 19 once. With neither print, the same action still returns 41.

This is a private comparison from [report-pair at 0f76647](https://github.com/e-wrks/cod-seed/tree/0f76647af05eb601d896a13acf49d7b9455a271c/workloads/level-3/report-pair). The two literal inputs are from [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7848985188). The governing proposal is [v0.5.0 Calls, Head prerequisites and implementation environments](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#head-prerequisites-and-implementation-environments), together with [BuiltinModules, Standard exceptions and output](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/BuiltinModules.md#standard-exceptions-and-output).

## Replay

Use the primary checkout with Git history, the preserved 1259b0c pair, matching libraries, archives and pinned SDK. Run serial preparation on the private lane from the repository root.

```sh
d=workloads/level-3/print-ceiling
trial=$(mktemp -d /ws/EvtWorks/cod-stages/print-ceiling.XXXXXXXX)
bash "$d/prepare.sh" "$trial"
bash "$d/replay.sh" "$trial"
```

[Preparation](prepare.sh) records 50 installation hashes before any build, assembles the historical private sources and builds the previous and changed drivers with the same seed. Both compare the generated C providers to the installed pair's build inputs. [Replay](replay.sh) prints the directories containing the actual sources, results and diagnostics. Set `JOBS=1` for serial client checks.

| Comparison | Source runs | Commands |
| --- | ---: | ---: |
| Installed first and checked | 26 | 78 |
| Previous private driver, reduced cases | 71 | 213 |
| Changed driver, reduced cases | 95 | 285 |
| Output placement and Stamp, both drivers | 38 | 114 |
| Previous report matrix, changed driver | 66 | 198 |
| Traces and handler regressions | 190 | 570 |
| Total | 486 | 1,458 |

Each source runs through declaration checking, provider generation and hosting. All 174 rejected provider directories were empty. The 16 separate object links include additional provider checks for native observers. The comparison makes no installation or public compiler change.

## Admission before command supply

On the previous driver, the symbolic operand check resolved the canonical print symbol and then kept only a void result. The requirement walk also skipped every module-zero identity. A printed 19 could therefore cross an empty ceiling.

[The patch](compiler.patch) retains a payload-free case of the existing callable evidence at the checked call. It enables the requirement check even for a helper with no other symbol inputs. The existing walk handles the builtin procedure key in module zero, follows the same local family and imported interface edges as other requirements, and checks the completed receiver at presentation. Only the command's incoming use needs no further installation. No new procedure capture or emission path is involved. Recovery can use a completed local receiver before an independent bad return, under the same conditions as a published empty cap.

[Reduced comparisons](verify_print.py) cover the following distinctions.

* A deferred print, deferred call, local relay, later helper declaration and imported unary helper all require output. Adding a printing overload to a silent helper changes admission in either order even though it never runs. Changing only its family name restores the silent result. The private check also conservatively counts a print inside a literal false branch.
* Both selection spellings can rename the symbol to `@show`. A ceiling using another alias of that same symbol works. A local scalar named `@print` cannot cover it. Removing selection fails at name binding.
* Changing the declaration to `cap Output with (@print);` and the presentation to Output gives one 19 or no output when idle. The proposed `cap Output { using @print }` stops at 2:12 in both private readers. This trial uses the earlier spelling without a source rewrite in the compiler.
* The installed drivers accept the historical program without caps. Lists on both method and action give 19. Either list alone stops at 11:5 with code 186. The installed readers stop on all three cap declarations at 2:1.
* Checking and provider generation retain both the presentation diagnostic and a later independent return mismatch at 17:33 in the reduced case. With both defects hosting stops at the return mismatch. The isolated admission failure is visible in all three modes.

An imported niladic void helper stops at 7:5 in standalone signature checking on both drivers. Hosting reaches admission and distinguishes the two ceilings. Adding another call operator directly to Check stops earlier with code 186 in either order. The visible overload result above uses the ordinary helper family.

## Scores and independent requirements

[The report checks](reports.py) preserve **5213, 5512, 5618, 5813**. Only the original ReceiverPrint expectation changes in the 66-case matrix. With the reporter silent, the old driver emitted four 19s from Inspect. The changed one rejects at 37:5 through the formal and 30:5 directly. Moving the markers to the two report use sites, or four direct sites, restores four 19s while keeping the receiver empty. A nonempty Output cap on the scoped view formal still stops at 28:92 on both drivers. The successful Output comparison uses the niladic receiver.

[Stamp.cod](Stamp.cod) supplies a separate procedure reading a scalar. Installing 13 before capture and 7 before the second report gives **5226, 5525, 5625, 5820**. Missing capture, missing procedure and expiry after the first report reject. Moving the use into Inspect rejects at 40:5 even idle under the caller's installations. Installing both inside gives **5226, 5525, 5631, 5826**. Printing in Stamp itself still stops the explicit procedure installation at 39:5, code 11.

## Instrumentation and cost

[Trace checks](traces.py) keep the historical clients intact. Seventeen previously admitted trace cases now reject. Three use the bare handler trace or just its 10 or 20. Six mark the fallback receivers on ordinary return or transfer, including cancellation and cold use. Two mark the selected prices in cap-agreement, two mark the charges in cap-invocation, and four mark depth-two invoice and estimate visits in cap-reentry. These counts include the cold variants. They describe the sampled programs.

For genuine console output the instrumented clients explicitly name separate traced caps. The handler uses the original Traced comparison with one declaration and one presentation changed. Fallback, offers, charges and Estimate name two traced caps each, Invoice one. Each adds one print requirement per affected cap and updates references consistently. The previous handler-order clients already include print on their traced residual caps. The ordinary programs retain their original promises.

The table counts changed lines per instrumented file, including renaming the contracts and their references. The repairs preserve the original trace and add no execution steps.

| Historical trace | Admission failure | Changed lines |
| --- | --- | ---: |
| TraceBare, Only10, Only20 | 31:5 or 30:5 | 2 |
| Return and Transfer, each with Entered, MarkedCancel and NoEntry | 32:5 | 4 |
| Marks / ColdMarks | 43:5 | 7 / 6 |
| ChargeEntered / ChargeCold | 34:5 | 4 |
| InvoiceTrace2 / InvoiceCold2 | 40:5 | 10 |
| EstimateTrace2 / EstimateCold2 | 51:5 | 13 |

[Linked comparisons](costs.py) also use a test-only C observer in place of console markers. The original handler caps then remain unchanged. Standard output is 41, 1, 43, 99. The observer sees 10, 20, 10 three times, then 10. The silent report records four scorer entries and no standard output.

| Object on this host | .text bytes | Regional requests | Requested bytes |
| --- | ---: | ---: | ---: |
| Silent Check | 1,747 | 1 | 8 |
| Caller print or Output receiver | 1,795 | 1 | 8 |
| Idle Output receiver | 1,603 | 1 | 8 |
| Report | 559,419 | 9 | 330 |
| Silent report with observer | 559,883 | 9 | 330 |
| Original handler | 7,267 | 2 | 25 |
| Handler with declared console trace | 8,243 | 2 | 25 |
| Handler with native observer | 8,419 | 2 | 25 |

The two drivers produced equal procedure size counts and reservation totals on the five shared uninstrumented links. Driver object `.text` grew from 131,330,303 to 131,347,599 bytes (+17,296). Output adds one distinct symbol to the existing per-symbol family analysis where needed. Repeated calls share that identity. The patch adds no runtime field, dispatch or allocation.
