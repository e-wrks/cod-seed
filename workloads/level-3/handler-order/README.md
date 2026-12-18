# Does handler order matter?

[Order.cod](Order.cod) and [Earlier.cod](Earlier.cod) are the [two complete #77 inputs](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7837938026). The [private comparison](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7838627210) tests [draft #72 at 8f87ccf](https://github.com/e-wrks/cod-lang/blob/8f87ccf5bc78a7011d25c4cff01787f502b5303c/design/ActionReceiverConstraints.md#does-handler-order-matter) against the synchronous return rules in [v0.4.0 Calls, Bottom-returning here symbols](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#bottom-returning-here-symbols). The [companion paper](https://github.com/e-wrks/cod-effects/blob/54140aea76fe7bd541d1f6cf6471d7195b2bce40/papers/EffectfulLambda.md#does-covering-the-same-requirements-make-two-compositions-interchangeable) asks when the two compositions may be exchanged.

The saved Reader needs both a token and a rejection destination. Guard supplies the destination and presents its result as NeedsToken. Feed supplies the token and presents its result as CanReject. Both compositions therefore have all required supplies. They still differ on a miss.

| Outer call | Token 0 | Token 3 | Token 9 | What happens on rejection |
| --- | ---: | ---: | ---: | --- |
| `feed(caught,v)` | 11 | 14 | 51 | The inner guard returns 41 to feed, which adds ten |
| `guard(fed)` | 11 | 14 | 41 | The outer guard returns 41 to demo, skipping both additions |

## Equal answers still expose the order

The marked variant prints 40 in the installed rejection body and defers 20 in guard and 30 in feed. It includes print in both residual contracts. The first marker in each row below shows which cleanup runs first on a hit. On a miss the rejection body runs before either cleanup.

| Outer call | Successful zero | Miss | Miss with feed adding zero |
| --- | --- | --- | --- |
| Feed | 20 30 11 | 40 20 30 51 | 40 20 30 41 |
| Guard | 30 20 11 | 40 30 20 41 | 40 30 20 41 |

[composition.py](composition.py) reverses the written calls at each matching token, repeats with both increments, and checks the complete sequence including the successful pair. Cold construction with markers prints only the final client marker. The explicit residual caps express what another call must supply. They cannot establish that exchanging the two wrappers preserves observable behavior.

## What ran on the private booter

The unmodified [7d6f2ab profile](../cap-handler/README.md) checks and executes Order.cod as written. The same run body calls the action received under M. Both feed and guard call run. Each has one call site in its corresponding receiver method and two in demo. An explicit-clause version and a consistent renaming of the cap parameters give the same four answers. No new compiler patch, adapter, handler capture or effect subtraction is involved.

[check.py](check.py) checks declarations, provider generation and hosted execution for each comparison. The expected negative results all rejected. Rejected provider directories stayed empty.

| Change | Private observation |
| --- | --- |
| Omit the inner rejection installation, keep both customer supplies active and never invoke either wrapper | The caught presentation fails at 45:5 with NeedsToken at 6:1 |
| Omit the inner token installation under the same conditions | The fed presentation fails at 46:5 with CanReject at 7:1 |
| Keep the receiver methods intact and omit just the outer installation | Construction succeeds. Calling the wrapper requires the missing supply |
| Call a residual action again after the previous covered invocation returned | At 52:1 the compiler reports the missing token or names the canonical reject symbol |
| Make Probe return the token without rejecting | 11, 11, 20, 20. Both obligations still apply to the saved Reader |
| Make Probe return a constant zero | Four elevens. Both internal omissions and both uncovered outer uses still reject |

The isolated omission comparisons bypass a single wrapper with a direct call, then repeat using a separately named copy of the helper with one installation removed. The two negative paths agree. The copied inner helpers move the binding diagnostics to 48:5 and 49:5. The corresponding outer changes report the missing supply at demo's call at 54:1. The positive comparison uses only the original three helpers.

**Restoration.** After constructing both actions, demo supplies token five and installs a handler returning 99. All four answers stay unchanged. Running the saved Reader next gives five. Changing only the outer token to nine gives 99. Omitting only the outer guard's own handler in the presence of both customer supplies gives 11, 11, 51, 99. The final miss leaves demo before its pending print. Omitting only the outer feed's installation gives 16, 11, 16, 41 and the saved probe still gives five.

**Immediate helper reads.** Replace feed's ten or guard's one with a read of a third symbol, fee. Reader stays unchanged. The corresponding receiver must allow fee in its residual cap even if unused with all supplies active. A call reaching the helper directly and a call reaching it through the receiver both require fee. An expired fee fails. With fee four, changing feed gives 5, 5, 45, 41. Changing guard gives 14, 14, 51, 41. Removing the read while leaving the wider residual contract makes the distinction visible. Direct use of the helper with the other wrapper succeeds without fee, while passing the selection with the wider contract still requires it.

## Cost and limits

[costs.py](costs.py) links nine objects against the same runtime and measures caller code with GNU size. Each execution makes three regional reservations totaling 41 bytes. The unmarked private caller uses a single 343-byte run at two direct sites, a 637-byte feed at three and a 697-byte guard at three. The concrete private control preserves the call chains with three run procedures and two each for feed and guard. Sharing saves 2,256 bytes of caller text including alignment.

| Caller | Lines | Object .text bytes |
| --- | ---: | ---: |
| Installed concrete | 49 | 9,163 |
| Installed with extracted inner helpers | 55 | 9,787 |
| Installed marked | 53 | 11,115 |
| Private concrete helper copies | 68 | 10,379 |
| Private generic | 51 | 8,123 |
| Private marked | 53 | 9,115 |
| Private marked with feed adding zero | 53 | 9,099 |
| Private with either restored token | 54 | 9,459 |

The c5b4b2b compiler accepts the concrete private variant and stops on the generic invocation at 15:12. The current private compiler stops on the historical explicit list at 7:35. This comparison keeps the two vocabularies separate. The evidence covers the named local caps, niladic UInt64 actions and two actual handler orders. It establishes no general equivalence rule.

## Installed comparison

Both installed 1259b0c stages stop on the first cap at 5:5. Earlier.cod uses [v0.4.0 explicit incoming lists](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#incoming-bindings-and-checked-departures), direct receiver bodies, one Reader helper and concrete outer procedures. Extracting the inner operations into two separate helpers with Reader lists preserves the results. The installed unused incompatible method checks report an unproved scalar supply at the receiver declaration, including for a missing rejection installation. At an uncovered outer call they do distinguish a missing token from a missing here symbol.

## Independent replay

Use the installed 1259b0c pair, matching SDK and GNU binutils on a free private build lane. From the repository root run

```bash
set -eu
h=workloads/level-3/handler-order
w=$(mktemp -d /ws/EvtWorks/cod-stages/handler-order.XXXXXXXX)
bash "$h/../cap-invocation/prepare.sh" "$w"
bash "$h/replay.sh" "$w"
```

The replay checks 1,734 commands, including 894 handler-order commands and the 840 prior cap-handler checks, plus nine linked runs. The build reconstructs the earlier sources serially and compares generated providers. The scratch directory retains the generated clients, per-command logs, provider directories, linked objects and observations. There is no successor self-build or public installation.
