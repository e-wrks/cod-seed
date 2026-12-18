# Which adjustment does the cap include?

[Quote.cod](Quote.cod) runs unchanged on the private driver. The cap includes `@print` and `@charge`. The method uses `@out` and `@rate`. These are two pairs of names for two symbols. The observed output is **19 42 / 19 48 / 19 42**. The adjustment is 1, then 7 inside a full scope, then 1 again.

Change only the source of `@charge` to [Other.cod](Other.cod). Even with both adjustments installed, the same presentation fails. Other and [Rate.cod](Rate.cod) contain identical bytes, but each defines its own symbol. A supply for Other cannot authorize the receiver's read from Rate.

The comparison follows [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7850442670), the [free-symbol decision](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7843591712) and the v0.5.0 proposal in [Source, Cap declarations and binders](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Source.md#cap-declarations-and-binders) and [Calls, Cap declarations and parameters](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#cap-declarations-and-parameters).

## Inputs and results

| Input | Previous private driver at f21b320 | This trial |
| --- | --- | --- |
| [Output](Output.cod), the [reduced caller](../print-ceiling/Check.cod) with the proposed Output declaration and presentation | Stops at 2:12 | 19 once, silent when idle |
| [Rated](../rated-scorer/Rated.cod), original private receiver order | Stops at 21:11 | 19 before each of 5226, 5519, 5621, 5820 |
| [Quote](Quote.cod) | Stops at 5:11 | 19 42 / 19 48 / 19 42 |
| [Ordinary](Ordinary.cod), no action annotations | 19 42 / 19 48 / 19 42 | Same trace |

The [private patch](compiler.patch) changes only the booter's ParserInput and ModuleParser. It reads the braces, requires `using` and a symbol reference in each entry, accepts empty bodies and a trailing comma, and recognizes the closing brace as a declaration boundary. It keeps every reference site in the existing effect sequence. Name resolution checks each spelling. The existing symbol-set construction orders and deduplicates resolved entries. The cap retains its own declaration identity. No runtime field, new installation, lowering or source translation is needed.

[Quote checks](check_inclusions.py) exercise both selection forms, reversed directives, reordered entries, repeated aliases, comments, trailing commas, the short and braced empty forms and ordinary uses of `cap` as an identifier. No edits to the four callers above are needed.

* **Presentation.** With the two different definitions and both supplies, rejection points to 15:5 when supplies follow the action, and 17:5 when they precede it. The related declaration is at 5:1. The idle case also rejects. Including both distinct symbols or choosing the receiver's actual symbol permits **19 46 / 19 48 / 19 46** with Rate set to 5 and Other set to 1. Ordinary gives that same trace without an action. If the only edit is to redirect charge and no supply for Rate is added, the existing startup error at 21:1 can mask the admission diagnostic.
* **Invocation.** Without the outer supply the first or last call alone fails. The middle call alone prints 19 48. With no calls, no adjustment is needed. A silent method returning 41 still requires the declared supply when called. With both definitions included, removing either required supply fails. Choosing or repeating two aliases of the same definition adds no second obligation.
* **Identity.** A bill parameter using Rated works. A second cap Twin with the same two symbols under the method's spellings rejects the argument at 19:19. [Scoped checks](ratings.py) also reject both deliveries to a distinct cap and retain a later independent return mismatch.
* **Fresh owners.** Rated passes a single selection through report. The written `G,N,S` method order stays intact. The two calls use fresh owner pairs for the two receipts. Swapping the receipts, sharing all stores, renaming private roles and using reversed labels are checked separately. Omitting 3 gives 5631 for the third answer. Omitting the reporter's 7 gives 5226 / 5525 / 5621 / 5816. An idle action still rejects either missing receiver permission under ambient supplies.

Checking and provider generation retain the later 21:33 return error alongside the idle two-supply rejection. The malformed list controls also retain the later syntax error at 22:17. Hosting may report a bad return first. An unknown inclusion fails at its own symbol, including 5:33 for `@missing`. The previous name-resolution boundary still stops before an independent bad return in that case. The reduced niladic Twin mismatch also stops at the first incompatible argument. The diagnostic for an uncovered cap refers to a symbol without naming it.

The [installed pair and prior controls](prior.py) preserve the old spellings separately. Installed 1259b0c stops at 5:5 on Quote. Its matched historical method and action lists give the original trace. The wrong definition fails at 14:5 with code 186. The private list spelling continues to serve as a historical comparison only. This test makes no compatibility commitment. It does not implement direct members, qualified lookup, inheritance or publication of nonempty caps.

## Emitted code

[Linked clients](measure.py) use the same native observer as earlier trials. The cold program records selection once without entering the receiver. The live and two-definition clients each record one selection and three entries. Editing the price to 44 after the first read gives 19 42 / 19 51 / 19 45. The scoped client records one selection, two parses and cleanups, two reports and four receiver entries. Moving all four stores between reports leaves the trace unchanged at both 32 and 64 regional bits.

| Client | Procedure symbols | Object .text bytes | Regional requests / bytes |
| --- | ---: | ---: | ---: |
| Quote, historical list on previous driver | 2 | 2,435 | 1 / 8 |
| Quote, braced or repeated | 2 | 2,435 | 1 / 8 |
| Ordinary | 2 | 2,499 | 1 / 8 |
| Output | 2 | 1,795 | 1 / 8 |
| Rated, previous list or exact braced caller | 207 | 559,995 | 9 / 330 |

The console-independent selection and entry probes add 192 text bytes to Quote and 576 to Rated. The compiler driver object's .text grew from 131,391,775 to 131,414,271 bytes (+22,496). Repeated written entries still occupy syntax and recipe rows until the canonical set is formed.

## Replay

From the primary checkout use Git history, the pinned SDK, preserved 1259b0c tools, matching libraries and native archives. Run on the serial private build lane.

```sh
d=workloads/level-3/cap-inclusion
trial=$(mktemp -d /ws/EvtWorks/cod-stages/cap-inclusion.XXXXXXXX)
bash "$d/prepare.sh" "$trial"
bash "$d/replay.sh" "$trial"
```

[Preparation](prepare.sh) snapshots the installation, builds [the previous profile](https://github.com/e-wrks/cod-seed/tree/f21b320cc4570099bd0962b9ff2cf77140278851/workloads/level-3/rated-scorer) and uses its seed for the changed driver. Both builds compare C provider outputs against the preserved build inputs. [Replay](replay.sh) prints the generated client and log directories and verifies all 50 original hashes. Use `JOBS=1` for serial client checks.

The replay matched 339 cases per mode, **1,017 commands** in all. They comprise 36 installed controls, 17 previous-driver checks, 94 inclusion and ordinary cases, 96 output and handler checks, and 96 scoped and historical scorer cases. All 175 rejected provider directories were empty. The 13 linked clients and native observer setup are counted separately.
