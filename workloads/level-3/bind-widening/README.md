# Binding an unsigned byte to two different formals

**One private Ordinary implementation serves all three calls.** The same Source goes to Small and Large. The very same Large also handles Batch. At 41 and 300 the answers are **42, 141, 400**. At 255 and 300 they are **256, 355, 400**. No step inserts an adapter, changes a participant or chooses a continuation from the delivered number.

This is the [#77 comparison](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7842489956) against [draft #72 at dc86a2e, Calls § Passability at an action parameter](https://github.com/e-wrks/cod-lang/blob/dc86a2ea51a29f21f511ec8969068680b7b6f226/spec/Calls.md#passability-at-an-action-parameter). The numeric rule comes from [v0.4.0 Storage § Numeric conversions](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#numeric-conversions). Only the two unsigned widths are in this comparison.

## What compiled

[WidthBind.cod](WidthBind.cod) is the original proposal. The installed drivers stop at 18:29 on the action spelling. The previous private driver at [5810ea3](../bind-passability/README.md) and this trial stop at 18:5 without Ordinary membership. The running client keeps the original import, data definitions, methods, action annotations and bind expressions. It adds four separate conformance declarations before demo.

```cod
data Source <: Ordinary;
data Batch <: Ordinary;
data Small <: Ordinary;
data Large <: Ordinary;
```

[widths.py](widths.py) stages the existing 15-line vocabulary and 16-line provider as siblings. It changes the provider's import path and adds a two-line library entry that re-exports the operator from the vocabulary and Ordinary and Monad from the provider. This keeps the selected implementation visible. The previous private marker `val const A` remains on the requirement, the implementation and Bound.next. It carries a private obligation in the staged compiler. The trial does not implement literal ∃ syntax, infer caps or publish a new Monad interface.

| With those four declarations | single to small | single to large | full to large |
| --- | --- | --- | --- |
| Earlier fixed value signature, either private driver | 42 | Rejects | 400 |
| Marked signature at 5810ea3 | Rejects | Rejects | 400 |
| Marked signature with [compiler.patch](compiler.patch) | 42 | 141 | 400 |

The old marker recognized only UInt64 value inputs and the prior readonly view. Restricting a continuation slot to the producer type also prevented widening. The new comparison keeps the result type A fixed. At a marked input it reads the selected continuation's checked value formal P, looks up the established producer binder and applies the ordinary lossless relation from A to P. Unmarked signatures retain ordinary matching. Changing only Large's action annotation to UInt8 still fails at 25:5, even with every bind removed.

The private member key distinguishes both width and default versus explicit val reception. Storage checks require the same witness on the method and Bound.next. The receiver check reads that witness when checking `self.next(self.first())`. Removing the marker from either side of implementation agreement rejects at 11:18 in Provider. Dropping it from the field fails body checking at 26:20. So does substituting B in that field, including when A and B are both UInt64. This keeps the field tied to the original parameter.

UInt8 already arrives as a nonnegative scalar word. The checked receiver plan passes that word to the selected entry after the producer completes successfully. No extra conversion instruction, witness word, receiver, or runtime branch is needed here. The continuation's own public signature stays fixed. The trial stops on the separate UInt32 profile probe and makes no claim about other widening conversions.

## Observable checks

* [Widen.cod](Widen.cod) gives 42 twice on both installations. With the larger increment, ordinary calls distinguish 42 from 141. A UInt64 result rejects at the UInt8 use even with value 41 or an untaken branch. The earlier library accepts either identity in isolation. Its mixed bind fails at 19:19 or at 18:19 when attempted first. The version changing Large itself can serve the byte but changes its contract.
* [WidthPromote.cod](WidthPromote.cod) preserves the installed workaround. [WidthTrace.cod](WidthTrace.cod) includes its historical incoming print clauses. The installed run gives `1 10 11 42 10 11 20 355 20 4294967397 10 11 20 101`. Its idle control prints only 1.
* The private client constructs all three plans in each of the six orders. Each ordering runs both byte paths on all 256 inputs and retains the batch answer. Reordering the calls and changing both producers after construction gives `400 141 42 256 355 4294967397 100 1`. The high-bit batch gives 9223372036854775909. A final input of 18446744073709551515 reaches the UInt64 maximum after adding 100. The imported two-step helper also runs `twice(single,large,large)` and gives 241.
* The unused `full >>= small` fails at 26:18 before the valid plans and 29:18 after them, with full initialized to 41. The checking commands also locate the independent return error at 33:33, report incomplete checking and leave the provider directory empty. Hosting stops at the bad bind. An untaken branch also rejects.

## Entries and costs

[costs.py](costs.py) links separate instrumented clients against the [native observer](../bind-passability/visit.c). Only those clients add marker calls. Neither the provider nor the unchanged methods used for the cost comparison require an incoming print symbol. Marker 1 follows construction. Source entry and cleanup are 10 and 11, Batch is 12, Small is 21 and Large is 20.

Normal and reversed construction both produce only 1 when cold. Invoking the three plans in written call order gives `1 10 11 21 10 11 20 12 20`. Repeating the wider plan after a write adds `10 11 20`. When producer cleanup fails, the sequence stops at `1 10 11`, the handler prints 91 and the pending result remains 41.

| Uninstrumented caller | Client lines | Object .text bytes | Reservation requests | Requested bytes |
| --- | ---: | ---: | ---: | ---: |
| Installed direct | 26 | 4,547 | 4 | 11 |
| Installed Promote | 32 | 10,931 | 9 | 140 |
| Private shared provider | 33 | 10,595 | 7 | 107 |
| Private second use of small instead of large | 33 | 9,747 | 7 | 107 |
| Private with Promote | 38 | 11,315 | 9 | 140 |

In the same private build the explicit adapter needs its receiver, one more bind, five more client lines and 33 more requested bytes. Repeating the exact first pairing instead of widening changes only the second selected continuation. The two source and result types stay fixed. The widened program contains one more 815-byte procedure and the same runtime reservation counts. The private checker patch changes three files. The driver object's .text grew by 31,216 bytes on this host. Measurements use the default width.

## Replay

Use the preserved 1259b0c installation, matching archives, pinned SDK and repository history. From the repository root, on the serial build lane, run

```sh
trial=$(mktemp -d /ws/EvtWorks/cod-stages/bind-widening.XXXXXXXX)
bash workloads/level-3/bind-widening/prepare.sh "$trial"
bash workloads/level-3/bind-widening/replay.sh "$trial"
```

[prepare.sh](prepare.sh) uses the previous private setup, including its pre-build installation snapshot. The prior compiler stays in `trial` and only `final` receives the widening patch. [check.py](check.py) uses the same complete program for checking, provider generation and hosting. The printed result directories retain the staged sources, logs and native observations. The earlier mixed clients run on the final driver. The unrelated Projection relocation case remains deferred.

The verified run produced **260 logs per mode, 780 commands**. Installed controls account for 210, previous and fixed signatures 48, implementation agreement 24, widening clients 195 and mixed clients 303. All 409 admissions and 371 rejections matched, including empty provider directories for failed provider commands. All 13 separate linked executions and 50 installation hashes matched. No public compiler, library or installation changed.
