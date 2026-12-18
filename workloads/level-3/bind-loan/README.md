# Binding a selected counter

**One imported Ordinary implementation passes the selected counter to either continuation.** Both answer 50. Add leaves the counters at 49 and 49. Increment changes the first to 50 even though the producer's field now selects the second. Every exercise starts with fresh counters and constructs both plans before choosing one to run.

The [caller](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7844183754) and [review scope](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7844199603) test [draft #72 at 7262cb7, Calls § Passability at an action parameter](https://github.com/e-wrks/cod-lang/blob/7262cb728ab521316f65962a389b79e3a3ec759f/spec/Calls.md#passability-at-an-action-parameter). Ordinary controls use v0.4.0 [Storage § Binding, access and placement](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#binding-access-and-placement) and [Reference assignment and swap](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#reference-assignment-and-swap).

## Which call ran?

[PickLoan.cod](PickLoan.cod), [TwoPicks.cod](TwoPicks.cod) and [PickBind.cod](PickBind.cod) are byte copies of the three design inputs. [loans.py](loans.py) derives all edits in private scratch. The first two run on both installations at 1259b0c. The staged drivers use the approved generic declaration spelling for those two.

| Input | Installed | Private baseline 8e98c16 | With this patch |
| --- | --- | --- | --- |
| Ordinary producer, plus and increment | Both triples | Both triples | Both triples |
| PickBind as supplied | Read stops at 6:44 | Receiver at 6:6 | Missing membership at 26:5 |
| PickBind with the earlier spelling and import | Receiver at 6:6 | — | — |
| Ordinary producer and writable action | Action binding at 27:5 | Action binding at 27:5 | Both triples |
| Writable Increment alone with membership | — | Action binding at 24:5 | 42, 42, 49 |
| Prepared read followed by separate calls | — | Receiver at 6:6 | Both triples |
| Both binds with membership | — | Receiver at 6:6 | Both triples |

The adapted caller adds three memberships. Pick takes inline `<: Ordinary` because its separate declaration stops at 20:6. Add and Increment take two separate lines. The original participant bodies, actions and calls stay intact. The [previous library setup](../bind-widening/widths.py) stages the same vocabulary and provider with a relative import and a two-line re-export. The previous private `val const A` marker remains on the requirement, implementation and stored input. Changing either side alone fails at Provider 11:18. Dropping it on the field or substituting B for A there blocks both specializations even though the underlying words agree. There is no adapter receiver, generated client procedure or new Monad rule. Literal existential syntax remains outside this encoding.

## Delivery and rejection

The [private compiler patch](compiler.patch) checks the local placed receiver's niladic loan against its own owner. The writable unary method and the action annotation must agree. A declaration produces no startup load. A direct call uses the checked receiver controller, and the ordinary argument path checks access and owner. A scalar result from the earlier one-counter test now reaches the bind with Increment and rejects at 20:21. Its separate unplaced loan producer still stops at 6:6.

For the imported operation, the selected continuation supplies the formal. The specialization key distinguishes read access, implicit or explicit value reception and writable reception. The pair stores two action selections. Its invocation uses the common controller and one returned locator. After successful producer cleanup, the value specialization resolves the locator and loads the word. The writable specialization passes the locator and a three-word local owner view without allocation authority. No pending loan lives in the pair. Both specializations propagate failure before entering the continuation.

| Change | Preview, old, next | Commit, old, next |
| --- | --- | --- |
| Write 49 to old and redirect during cleanup | 50, 49, 49 | 50, 50, 49 |
| Write 59 to old instead | 60, 59, 49 | 60, 60, 49 |
| Also write 70 through the redirected field | 50, 49, 70 | 50, 50, 70 |
| Explicitly return the new target during cleanup | 50, 49, 49 | 50, 49, 50 |
| Redirect before the first invocation | 50, 41, 49 | 50, 41, 50 |

The explicit return replaces the pending selection in the ordinary, direct action and bound clients. Keeping the original selection and changing both counters to 71 and 83 after reception gives 72, 71, 83 or 72, 72, 83 on direct calls. Returning plain bits before cleanup in the ordinary client gives 42. In the two-reception write case the second increment gives 50, 50, 50. Aliasing the first reception gives 51, 51, 49. Both ordinary and direct action receipts distinguish these cases.

A readonly result can feed Add. It fails with Increment even in an unused plan, a dead branch or a program invoking only preview. The same test with a writable Increment in another region fails for owner disagreement. [check.py](check.py) checks both construction orders, later independent return errors, empty provider output on failures and the ordinary diagnostic controls. The exposed annotations require exact access in this slice. The word transport is limited to one receiver owner and a UInt64 in that owner. No general loan transport or Projection relocation repair is claimed.

## Observations and costs

[costs.py](costs.py) links the client object with the existing [test observer](../bind-passability/visit.c) for entry counts. Only instrumented clients add a C declaration and four lines of markers. In both construction orders each cold fixture records only 1. Each call records producer 10, cleanup 11 and either Add 20 or Increment 30. A second plan used on the same fixture repeats 10 and 11 and receives the other target. Failed cleanup stops at 11, reaches handler 91 and leaves 41 pending. The two counters show 49 and 49. The four growth tests observe two large moves each across the fresh fixtures, after both plans are constructed or after a direct receipt, at regional widths 32 and 64.

| Uninstrumented caller, two fixtures | Lines | Client .text bytes | Reservations | Requested bytes |
| --- | ---: | ---: | ---: | ---: |
| Ordinary, installed or private | 35 | 7,087 | 8 | 50 |
| Direct calls of the selected actions | 42 | 8,043 | 10 | 52 |
| Two plans, both using Add | 43 | 10,575 | 14 | 180 |
| Two plans with distinct formals | 43 | 11,503 | 14 | 180 |

The existing pair costs one 32-byte reservation per construction. Passing the loan adds no regional allocation. The distinct second specialization contributes one 906-byte procedure over repeating Add. The private driver object's .text grew by 158,176 bytes on this host. These measurements exclude diagnostic strings.

## Replay

Use the preserved 1259b0c installation, matching native archives, pinned SDK and repository history. Run from the repository root on the serial build lane.

```sh
trial=$(mktemp -d /ws/EvtWorks/cod-stages/bind-loan.XXXXXXXX)
bash workloads/level-3/bind-loan/prepare.sh "$trial"
bash workloads/level-3/bind-loan/replay.sh "$trial"
```

[baseline.sh](baseline.sh) captures the installation hashes before the first build and stages the prior private sources. [prepare.sh](prepare.sh) applies only this comparison to a second copy. [replay.sh](replay.sh) retains the staged callers, separate command logs and linked traces in the printed result directories. It runs the earlier widening and mixed clients on the new driver, preserving the changed stop for a scalar supplied to Increment. The separate Projection case stays deferred.

The verified replay produced **378 logs per mode, 1,134 commands**. The ordinary controls and previous stops accounted for 219, actions and binds 159, loan agreement 24, widening 429 and earlier mixed clients 303. All 622 admissions and 512 expected rejections matched. The readonly and owner failures kept the later errors at 39:33 and 40:33 in both checking modes. The 18 separate linked runs included eight observed large moves. The alias traces showed only one producer entry per fixture. All 50 installation hashes matched.
