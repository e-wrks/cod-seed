# When does the continuation read the tree?

[Probe.cod](Probe.cod) parses one byte of eight copies of `4`. At return the end offset is 1. Producer cleanup changes the tree to 2. The wrapper later changes its own result slot to 7, grows the tree region and writes 3 to the tree. **Synchronous score returns 12. Transferring the prepared parts returns 13.** The complete borrowed view cannot enter after the wrapper retires.

This private comparison starts at e3ed966 for [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7824526796). The governing controls are [v0.4.0 lexical record results](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/ResultsAndCleanup.md#lexical-record-results), [explicit tail transfer](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/ResultsAndCleanup.md#explicit-tail-transfer) and the [#82 declaration spelling](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/Source.md#generic-clause-introducers). The [parser example](https://github.com/e-wrks/cod-lang/blob/51281cbef0fe8615b7b8c5745a52428e10d9efc2/design/ActionReceiverConstraints.md#one-offset-as-bits-and-as-a-loan) and [bind contract](https://github.com/e-wrks/cod-lang/blob/51281cbef0fe8615b7b8c5745a52428e10d9efc2/spec/libraries/Monad.md#invocation-contracts-under-composition) remain proposals.

## Replay

Use the primary Linux x86-64 checkout and its pinned SDK, 1259b0c runtime and provider objects. Reserve one private build lane. Run from the checkout root.

```sh
set -eu
h=workloads/level-3/bind-lifetime
work=$(mktemp -d /ws/EvtWorks/cod-stages/bind-lifetime.XXXXXXXX)
bash "$h/prepare.sh" "$work"
python3 -B "$h/verify.py" "$work"
```

[prepare.sh](prepare.sh) reproduces the [paired-results](../paired-results/README.md) private booter, then builds the trial from a copy with [compiler.patch](compiler.patch) using the same private seed. Both builds check their generated providers against the primary files. Only the two booters run the clients. The earlier separate checker has no role in their admission or execution. No installation, successor build or library change is involved.

[verify.py](verify.py) runs isolated client checks with four workers by default. Use `JOBS=1` for serial clients. For each of declarations, provider generation and hosting, expect six successes and four stops on the base and 34 successes and 27 stops on the trial. Every negative checks for absent output. Fifteen additional linked runs check movement, then one checks stack samples. [cases.py](cases.py) assembles input variants before compilation. To inspect and run individual sources use

```sh
for name in view parts transfer sequence loan Receiver Scalar ReceiverOther ScalarOther; do
    python3 -B "$h/cases.py" "$name" > "$work/Call.cod"
    "$work/trial/build/bin/cod-booter" --run "$work/Call.cod"
done
python3 -B "$h/cases.py" borrow > "$work/Reject.cod"
! "$work/trial/build/bin/cod-booter" --check-declarations "$work/Reject.cod"
```

## Ordinary calls and lifetime

The [original reader](../action-invocation-and-dispatch/invocation/Survive.cod) supplies Context and Parsed. The parser borrows the source in S, the session and diagnostic in P and the writable node in N. The delivered record contains two readonly target selections and two scalar slots. The scoring view is readonly and the scoring owner roles confer no allocation access. The wrapper grows N through the original writable context.

| Case | End of probe | Base | Trial |
| --- | --- | --- | --- |
| view | `return score(item)` | 12 | 12 |
| borrow | `effect return score(item)` | stop at call | stop on item at 51:25 |
| parts | `return scoreParts(item.past,item.root)` | 12 | 12 |
| transfer | `effect return scoreParts(item.past,item.root)` | stop at 51:19 | 13 |
| loan | synchronous return of item.root through score | 3 then 4 | 3 then 4 |
| relay | [pass the parts into an ordinary helper](Relay.inc), then transfer | 13 | 13 |
| anchor | separate writable Tree formal in N, still transfer item.root | stop | 13 |

The sequence control prints 1 when preparing the first argument, 7 and 3 from the wrapper after revision, then 13. Reversing both arguments and formals still gives 13. The same target procedure receives an ordinary call and a transfer in one program, yielding 12 then 13. S and N can coincide. A readonly role alone still cannot allocate there.

Passing the retiring view, returning the lexical past slot as a loan in N, escalating the tree loan, assigning either readonly component, demanding a writable tree at transfer, allocating through const N and selecting a tree under a dying owner all reject. For these fixed view consumers the patch retains the rejected site for the existing recovery walk. With a later independent Int64 to UInt64 return mismatch both standalone commands report it at column 33, mark remaining checks incomplete and exit 8. Hosting stops at the first failure. Broader body recovery is outside this comparison.

## Why the transfer needs an entry

The original survival test admits a product formal with an incoming owner descriptor. The projected tree has a checked locator and actual owner too. Extending just the selection check runs the anchored case. In the view-only probe the owner word comes from `receive_borrowed_view_owners`, which constructs a three-word descriptor **inside probe**. Its address expires before a musttail destination can use it.

The patch preserves the checks on access, presence, reservation, placement and surviving owner. A separate incoming descriptor can follow the existing forwarding path. For a borrowed view owner, the checked direct call records the actual and formal positions. Argument preparation copies the controller out of the local descriptor into the prepared owner word before cleanup, leaving the selected locator and independent bits intact. A successful dispatch uses a private copy of the selected procedure at the call's image ordinal. Its matching formal reconstructs a local descriptor with that controller and no allocator or span. Ordinary entry still expects its usual descriptor. The implementation adds no intervening call frame, new external argument or heap object.

The private path covers one such projected product loan to a readonly role in a direct local scalar-result procedure. The destination must receive the owner word at this formal. A further transfer from the specialized destination is conservatively refused, even if the next callee might be safe. A fresh descriptor built in that destination would have the same lifetime issue. Supplier transfers, imported targets and a general representation for arbitrary signatures remain open. Each qualifying call site emits its own entry.

## Failures and live selections

[Trace.cod](Trace.cod) uses an actual checked array bound failure at one of four sites. The caller keeps 41 until successful completion. Entry and cleanup of the producer print 10 and 11. Reception and wrapper cleanup print 20 and 21. The continuation prints 30 and 31. The outer handlers print 90 for a bounds failure and 91 for a residual cleanup failure.

| Event | Synchronous view or parts | Transferred parts |
| --- | --- | --- |
| Success | 10 11 20 30 31 21 **12** | 10 11 20 21 30 31 **13** |
| Producer fails | 10 11 90 **41** | 10 11 90 **41** |
| Producer cleanup fails | 10 11 91 **41** | 10 11 91 **41** |
| Wrapper cleanup fails | 10 11 20 30 31 21 91 **41** | 10 11 20 21 91 **41** |
| Continuation fails | 10 11 20 30 31 21 90 **41** | 10 11 20 21 30 31 90 **41** |

The synchronous loan has the same order, ending in 3 and then 4 after the caller writes through its retained alias. The [observer](../fixity-expressions/observe_move.c) forces movement for actual backing expansions. Each of the four forms runs with reserved space and with three large moves per five-case run at each of 32 and 64 regional bits. Only paths reaching wrapper cleanup grow N. [Loans](../../level-2/tail-transfer/Loans.cod) also preserves the selected target across source rebinding and six moves. [Depth](../../level-2/tail-transfer/Depth.cod) keeps a 208-byte success span and a 112-byte failure span at 22 and 2,000,002 stack samples on this host. These are controls for the existing dispatcher.

[model.py](model.py) separately predicts eight published and 32 withheld results over four forms, five outcomes and two backing conditions. Resampling the bits after producer cleanup predicts 23, reading the wrapper slot late predicts 73, and freezing the tree field predicts 12. The model treats an address-only selection as unavailable after a move.

## Which bind ran?

* [Full](Full.inc) tries the imported operator with niladic x and a readonly Parsed continuation. Even with source and tree both placed in g it stops at the result annotation at 59:18, also with k and the operator removed. [Mini.cod](Mini.cod) reduces the stop to a single bits slot at 10:18. Returning that view ordinarily and using a scalar action instead both give 2. Using concrete receivers in Full instead reaches a different stop, at 50:12 on forwarding the result of readOne(@live). Putting source and tree in g at the call alone does not prove the equation inside Read.
* [MiniBind.cod](MiniBind.cod) isolates the imported operator with two concrete receivers, a bits-only view and no installed context. Both method bodies check when unused. Composition stops at x on 15:20 with the generic call profile diagnostic. Changing the intermediate to UInt64 and the input mode of k to a value runs 20. The private library's value and reference cases leave the missing view handoff open. It needs lexical destinations within the invocation and a synchronous borrow of them by k. No general cap or shared bind implementation was added.
* [Receiver](Receiver.inc) constructs a concrete niladic receiver holding two regional references. Its invocation prepares two scoped actions, passes the installed context explicitly to the first, receives Parsed in lexical slots and lends the record to the second. This runs the complete intermediate handoff. [Storing those action fields](Fields.inc) stops on reading the field at 61:109. Declaring an independent local infix operator fails the standard monad identity check.
* [Scalar](Scalar.inc) really executes the imported `x >>= k`. The first action returns only the saved offset. The second has to look up the tree again via the installation. Its test cleanup surrounds scoreParts inside the second action. The library remains unchanged.

Receiver and Scalar print 9 after construction before installation and either child, then the synchronous traces above. Both reach 12. Changing only the producer's selected root to another live tree at 8 in the same N separates them. The concrete receiver and the ordinary prepared transfer give **18**, while the scalar bind gives **12**. Passing one scalar loses target selection even when the owner is known.

## Cost on this host

Linux x86-64 whole-object text bytes from `size` include pcl, supporting declarations and observations. Each comparison uses the same private compiler mode.

| Caller | Source lines | Object text bytes |
| --- | ---: | ---: |
| Ordinary view | 64 | 613,636 |
| Ordinary parts | 64 | 613,829 |
| Transfer | 64 | 619,324 |
| Returned loan | 66 | 613,940 |
| Additional writable anchor | 64 | 618,658 |
| Formal relay | 67 | 619,353 |
| Both entries in one program | 66 | 620,076 |
| Instrumented view | 88 | 618,159 |
| Instrumented transfer | 88 | 624,427 |
| Concrete receiver with traces | 109 | 623,652 |
| Imported scalar bind with traces | 96 | 624,262 |

The transferred call adds one 650-byte local procedure symbol over ordinary parts. The 5,495-byte whole-object increase also includes transfer machinery. The private compiler grew by 163,520 text bytes in this build. The formal relay adds a procedure and an ordinary call. The anchor adds a formal and an actual. The concrete receiver needs the two receiver references and local action bindings. The scalar adapter is shorter but changes the observable result on the second tree. No throughput or adoption inference follows from these sizes.
