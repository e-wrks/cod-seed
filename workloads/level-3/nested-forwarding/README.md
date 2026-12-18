# Keep the market selector, then choose a plan

Both private booters ran the outer selector through one, two and eight calls of the same generic `keep`. Ignoring the returned selector printed **1 7**. Calling only the selector printed **1 9 2**. With away supplies the live plan gave **751** and the saved home plan gave **1151**. The saved plan still reads today's tier, quantity and unit price. Only the live plan asks for the market again.

[Market.cod](Market.cod) and [Relay.inc](Relay.inc) are the source blocks in [cod-effects #31 at 6df215a](https://github.com/e-wrks/cod-effects/blob/6df215a6f2c722185e2dec5038138d325201d520/papers/examples/DeferredChoices.md). The comparison follows [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7831213701), its [exchange discriminator](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7831374013) and v0.4.0 [Callable selection and storage](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage) and [Monad operation families](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Monad.md#operation-families).

## Where requirements belong

| Observation | Original definitions | Exchange market and tier in definitions only |
|---|---|---|
| Complete live execution with both codes and quantity | Same price for equal codes, 75 for unequal codes | Identical traces for every pair at 2 and 10 units |
| Stop after selection | Needs market | Needs tier |
| Choose zero, shadow with market 1, tier 0 and ten units | Live 751, saved 1151 | Live 751, saved 751 |
| Select zero inside a helper, retire its installation, call the saved result | Needs tier and units | Needs market and units |

Each 42-case comparison has 26 valid programs and 16 required supply diagnostics. Both patches passed the original, one return, two returns and two returns with both Catalog entries composed inline. A further 32 cases per patch vary all subsets of supplies on the live path alone, before and after two returns. The two choices use one receiver owner. Each invocation still has its own input obligations.

Two checked faults coexist. A market departure prints 1, 9, cleanup 22, handler 66 and pending 41. If that step succeeds, the amount fault prints 1, 9, 22, 2, 10, 115, cleanup 33, handler 77 and 41. Removing either handler diagnoses its own invocation. The tests also put a departure in the tier reader and stop after a successful first selection without handling a possible later pricing failure. Returning the selected plan under a different outer owner rejects at 103:5. A Catalog in another owner rejects at 91:25. After a forced move and a price write, saved and restored live both give 1191.

## Two independent compiler profiles

**Earlier explicit lists.** Both installed 1259b0c booters reproduce the 15 original cases and the exchange comparison. The first unsupported keep is at 99:26 inside ignore and at 99:19 even if its result is unused. The formal already accepted the selector. The generic result path could not publish a second ready action with that nested contract.

[explicit.patch](explicit.patch) applies to a private copy of the released-spelling sources at 1259b0c. The selected generic body must consist of returning its one bound formal. After argument matching the checker compares the linked type, owner roles and each layer's effect binders in the two declaration recipes. Swapping the two symbol sets or erasing the inner set rejects at the application. Swapping the checked sets rejects even with an unchanged final scalar type. The prepared locator and tag pass through once. Only a later selector invocation allocates a two-word lexical destination for the returned selection. On a departure the caller never receives that result. An extra observable operation in keep stops on the unsupported body. Neither the method name nor a client rewrite selects this behavior.

**Inferred needs.** [inferred.sh](inferred.sh) rebuilds the [d234833 private compiler](../action-intermediate/README.md). Its client copies change the declaration introducers to ∀, omit the older incoming lists and remove F and H from the generic parameters. Checked departures stay explicit. The two erasure spellings become identical on this path. The explicit-list build supplies that negative evidence.

The d234833 baseline matched all 26 positive exchange cases and rejected the four missing outer supplies. It **incorrectly accepted the other 12 missing supplies** after selectIn. Missing quantity could give a fee-only answer of 1. In the original caller, omitting just tier or units in order also escaped checking. The baseline observations are preserved in the replay.

[inferred.patch](inferred.patch) retains the producer of a selected action even when its input is a scalar market code. The existing generic action plan transports the closed result term and its local origin through a call expression or a bound receiver. A method that actually invokes the returned selection, such as join, takes on that second demand. The checker records this when the method is passed, returned or stored. Charging both stages to the first call would fail the stop and shadow controls. The two patches run real imported bind and explicit join with their own unchanged libraries.

**Catalog.** The five-line prepare helper already returns an action with its result and owner established. Putting `return join(source >>= rates)` inside it also works. At either caller the corresponding bound composition retained the receiver and the whole method, with no projected field. The old initializer required a projected field index and rejected at 80:25, even with annotations. Both private patches read the checked method contract, compare it against the destination field and retain the existing entry for the field write. The owner, presence, reservation and effect checks still apply. The trial admits the two inline bindings independently or together. The helper remains the working spelling on the installations.

## Costs and boundaries

[measure.py](measure.py) links the actual objects with the existing observers for requests and movement. Each profile uses its own compiler and libraries. The inline row leaves the unused helper in the module.

| Client | Explicit .text bytes | Inferred .text bytes | Regional requests / bytes |
|---|---:|---:|---:|
| Original | 26499 | 21011 | 16 / 323 |
| One return | 26563 | 21075 | 16 / 323 |
| Two returns | 26579 | 21091 | 16 / 323 |
| Eight returns | 26675 | 21187 | 16 / 323 |
| Two returns, inline preparations | 27459 | 21971 | 16 / 323 |
| Two returns with forced growth | 27539 | 22051 | 17 / 1048915 |

The forwarding client adds the two helpers and one binding, growing from 113 to 124 lines. Inlining both preparations replaces two expressions. No extra regional allocation occurs through the eight returns. The growth row observed one large move at each regional width, 32 and 64. The inferred compiler's .text grew by 92,656 bytes relative to its freshly built baseline. File paths affect constants in .rodata. The installed executable uses a different build mode from the private builds.

- Eight identity applications still carry two invocation layers. A third nested layer in a concrete formal stops at 69:12. An explicit nested local annotation on the forwarded result stops at 96:5. The test uses inference at that binding. The checker covers closed niladic selections ending in a scalar and an unchanged formal return. General cap substitution and unrestricted value storage remain open.
- [Empty.cod](Empty.cod) isolates the earlier one-level limit at 14:16. The earlier nominal procedure check requires a nonempty incoming list for this conversion. Adding a superfluous factor to both sides changes the promise, requires a supply and gives 115 when supplied. Dropping only the result requirement rejects at 8:5. Both inferred builds run the empty contract unchanged apart from ∀ and give 115.
- The inference trial retains local producer evidence in a single compiled graph. This comparison makes no claim for arbitrary opaque modules, persistent reload, unconstrained return bodies or a public syntax decision.

## Replay

From the repository root with the matching installed pair and pinned SDK available, use a free private build lane. The scripts leave generated sources, observations and builds in the supplied scratch directory.

```sh
set -eu
h=workloads/level-3/nested-forwarding
w=$(mktemp -d /ws/EvtWorks/cod-stages/nested-forwarding.XXXXXXXX)
bash "$h/prepare.sh" "$w"
python3 -B "$h/verify.py" "$w"
python3 -B "$h/previous.py" "$w"
python3 -B "$h/measure.py" "$w"
```

[prepare.sh](prepare.sh) builds serially and compares generated provider sources and headers against the installed bootstrap. [verify.py](verify.py) checks 800 inputs across the five compiler profiles in declaration, provider and hosted modes, including observed baseline failures. All rejections must leave empty provider directories. [previous.py](previous.py) reruns 273 action-intermediate commands against the corrected inferred build. The 14 linked controls are separate. No installation, public library edit or successor self-build.
