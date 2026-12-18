# Which tree reaches the continuation?

**The imported bind delivered 115 then 75.** The reader first selects the spare and saves 1. Its cleanup changes that tree's past to 5, switches the receiver to the original and stores 7. The continuation still recognizes the spare by target identity. It reads the saved 1 and the live 5. The second invocation selects the original, saves 7 and updates its past to 5.

This [private comparison from 7944c95](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7828206417) uses v0.4.0 [Storage, lexical records](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#lexical-records) and [Results and cleanup, lexical record results](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/ResultsAndCleanup.md#lexical-record-results). The [fixed owner caller](https://github.com/e-wrks/cod-lang/blob/cc4ff18ab3906dfc6aae7bcefdeaf6d533ce3cfe/design/ActionReceiverConstraints.md#can-a-fixed-owner-supply-the-whole-intermediate) and [bind handoff](https://github.com/e-wrks/cod-lang/blob/cc4ff18ab3906dfc6aae7bcefdeaf6d533ce3cfe/spec/libraries/Monad.md#invocation-contracts-under-composition) are draft #72 at cc4ff18. The spelling of a general requirement remains open.

## Native paths

[Hit.cod](Hit.cod) is the one-call client. [cases.py](cases.py) writes complete sources before checking. Each receiver product names its owner and declares the Ordinary parent. The two tree loans and the receiver belong to the same live g. The caller can allocate there. The receiver method has only const owner G, even when it can update the receiver. There are no fresh invocation owners or installed views.

| Two calls | Readonly | Both pasts 2 | Writable | Two live results, last inspected first |
|---|---|---|---|---|
| Ordinary producer and consumer | 118 12 | 112 12 | 115 75 | 75 115 |
| Action x and ordinary consumer | 118 12 | 112 12 | 115 75 | 75 115 |
| Both actions and a named reception | 118 12 | 112 12 | 115 75 | 75 115 |
| Concrete receiver pair | 118 12 | 112 12 | 115 75 | Synchronous |
| Imported operation with explicit view formal | 118 12 | 112 12 | 115 75 | Synchronous |

For the readonly calls the owner changes just the reader's selection between calls. The score is 100 for the spare plus ten times the saved bits plus the current past. The readonly pair is a Work call operator. The writable pair uses a procedure taking a writable Work loan. Passing const Work stops at the child binding, 25:5. Both pair bodies use a named reception.

The application selects the operation from monad and the implementation from Ordinary.

```cod
using "monad" (>>=);
using "./Ordinary.cod" { Ordinary, Monad };
action x:[-> Hit[g]] with Ordinary in g = reader;
action k:[view const Hit[g] -> UInt64] with Ordinary in g = inspector;
action bound = x >>= k;
```

**One explicit adaptation.** In an isolated library root, [the requirement](../native-action-bind/native/Monad.cod), [the Ordinary implementation and its Bound.next field](../generic-action-architecture/native/Ordinary.cod) use `[view const A -> B]` in place of `[A -> B]`. These three edits add 33 bytes to the migrated scalar controls. The selected implementation constructs Bound[A,B,X,Y] once in G. The unchanged body calls `self.next(self.first())`. The trial specializes A to the local nominal Hit with its single owner equal to G, B to UInt64 and X and Y to the children's checked sets. Selecting just Ordinary loses the implementation at 27:20. The separate original value requirement rejects the view argument there. Two clients in one program specialize the same operation for Hit and a different nominal Other with identical fields. Either order preserves both sequences. There is no public Monad or library change.

[The private patch](compiler.patch) checks the published mode and the two local action contracts. It keeps the defining declaration and module in the type argument and matches the actual receiver owner at both arguments. The product projection must prove a present loan with the required type, owner and access. Two straightforward field reads compare resolved targets. The method body checker requires the consumer's readonly view mode to agree with the producer's intermediate type. The invocation plan carries the destination extent. This profile admits three lexical words for the intermediate, one scalar, one locator and one controller. It passes a fresh destination to the first invocation and supplies its address to the second only on success. The stored pair holds the two action selections. Neither the view nor its address is stored on it.

* In every form the construction marker 1 precedes visits 10 and 20 once per successful call. Changing the reader's saved value after binding gives 195 then 75. A late scalar supply gives 125 then 85. Omitting it rejects.
* A bounds error in producer cleanup gives 1, 10, 11, 91, 41. The continuation never enters and the caller retains 41. A checked Unavailable with payload 77 gives 1, 10, 11, 77, 41 through the imported operator. Without a handler the call rejects at 36:17.
* [The finite calculation](model.py) varies the bits, both selections and both initial pasts. Reloading the bits changes 36 first scores, reselecting changes 36 including 12 identity-only differences, doing both changes 54 and freezing the tree changes 48. Overwriting the first live record changes 54 reverse observations. The replay separately executes all 72 imported sequences and 72 reverse inspections against those predictions.
* At each of 32 and 64 regional pointer bits the [linked observer](../fixity-expressions/observe_move.c) sees one large backing move in each of four clients. Ordinary and Actions move after both receptions before either inspection. Pair and Bind move after construction before the first invocation. Moving inside a child without allocation authority is outside this test.

## Limits and rejection

The old [Mini](../bind-lifetime/Mini.cod) and [MiniBind](../bind-lifetime/MiniBind.cod) still stop at 10:18 and 15:20 on both stages. The ordinary Item control and scalar action give 2, scalar bind gives 20. The historical bare Reader declaration without a product owner hits the field lookup at 12:35. With the owner declared the base stage still stops at the projected result (12:35) or the action type (24:18). The trial checks a typed action. Direct `reader()` in its place still stops at 26:19.

The original fulfillment comparison admitted only value slots. Extending just the private library therefore stopped at Ordinary 11:18. The trial admits matching readonly view slots. Its checked two-call expression works. Writing a named local reception **inside the generic provider** still stops at client 27:20 with code 186. The receiver body recipe lacks that local binding. A fourth intermediate word hits the specialization limit there too. Wider support needs layout evidence in the generic plan and a body representation for the local lifetime. The ordinary named controls work independently. The earlier [installed-owner cases](../bind-lifetime/README.md) proceed past their action annotation. The original and imported Full stop at 50:12 and the two spare variants at 51:12 on returning readOne(@live). The result cannot prove the requested receiver-owner dependencies. [The regression driver](bind_checks.py) checks each against the prior annotation stops at 59:18 and 60:18. Arbitrary layout and installed owners remain open.

The checks reject a different nominal view with the same fields, a different actual owner, crossed result or input owners, a readonly receiver for the writable method, unauthorized allocation, writes through the view, returning a loan to its scalar slot and regional storage of the record. Checked and provider modes retain the independent later return error for the two writes, slot escape and different nominal bind. All rejected providers leave empty output. Recovery remains partial. For example, adding a later bad return to the unhandled checked call stops the earlier checking phase at 40:33 before the missing handler can be diagnosed.

## Costs

The [reservation observer](reservations.py) reuses [reserve.c](../action-invocation-and-dispatch/reserve.c). Two trees and the two receivers take four requests totaling 36 bytes at 32 bits and 48 bytes at 64 bits. Binding adds one 32-byte request for the two selections at either width. Zero, one and five invocations after construction all give the same five requests. These are requested regional bytes. The 24-byte lexical result area is live for one invocation. Two overlapping named receptions require distinct live slots.

| Full two-call client | Readonly lines | Writable lines | Readonly .text bytes | Writable .text bytes |
|---|---:|---:|---:|---:|
| Ordinary | 30 | 34 | 7187 | 8595 |
| Producer | 31 | 35 | 6755 | 7667 |
| Actions | 32 | 36 | 6339 | 7235 |
| Pair | 36 | 40 | 8051 | 9523 |
| Bind | 32 | 36 | 8635 | 9531 |

These are unoptimized x86-64 object sections from GNU size -A. The Bind line count excludes the private 15-line monad vocabulary and 16-line Ordinary implementation. The booter's .text grew from 129716901 to 129900741 bytes. No throughput claim follows from these sizes.

## Replay

Use the primary Linux checkout, pinned SDK, existing 1259b0c runtime and provider objects, Python 3.11 or later and the free private build lane. Run from the checkout root.

```sh
set -eu
h=workloads/level-3/view-bind
w=$(mktemp -d /ws/EvtWorks/cod-stages/view-bind.XXXXXXXX)
bash "$h/prepare.sh" "$w"
python3 -B "$h/verify.py" "$w"
bash "$h/regress.sh" "$w"
```

[prepare.sh](prepare.sh) reconstructs the private compiler used at 7944c95 and translates the trial with the same trusted seed, comparing generated C providers. It does not install or build a successor. [verify.py](verify.py) matched 732 commands, covering declarations, provider generation and hosted execution of 244 cases, including expected stops. It separately measured 18 objects, eight movement traces and eight reservation traces. Each observed directory retains the sources, outputs and diagnostics. [regress.sh](regress.sh) rebuilds the earlier private library roots for the choice, guarded advance and shared-bind checks.

The regression replay matched 117 choice commands, 159 guarded advance commands and 171 bind commands including the four original stops. The unary alternative retains its type mismatch at 19:18. An initial trial sent that invocation-owner case to the fixed-owner check and reported a layout limit. Keeping the original contract for independently bound roles restores its diagnostic. The earlier split between checking and hosting and the two historical presence controls retain their recorded outcomes.
