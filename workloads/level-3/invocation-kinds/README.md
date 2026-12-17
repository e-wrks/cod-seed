# One relay, two reader results

The author of [Roots](Roots.cod) forwards two actions before deciding where to call them. The first returns the input trees in order. The second returns them in reverse order. Both can use the same [keep](Relay.cod). A single call of `chooseReader(flag,d,r)` cannot promise one order to its caller. The first disagreement is already visible at `r`, even when the caller discards the choice or will use a single store.

This is a private comparison from [165f6e9](https://github.com/e-wrks/cod-seed/tree/165f6e988cf269a24db6fc7865476200ab5cb7b2). **A separate CoD checker admits the applications and produces closed procedures.** The private booter checks those procedures and runs the real bodies and receivers. Direct generic compilation remains open.

## Replay

Use the primary Linux x86-64 checkout, the pinned SDK, installed 1259b0c provider and runtime objects, GNU objcopy and one free private build lane. From the repository root run

```sh
set -eu
ulimit -s 65536
h=workloads/level-3/invocation-kinds
w=$(mktemp -d /ws/EvtWorks/cod-stages/invocation-kinds.XXXXXXXX)
bash "$h/prepare.sh" "$w"
python3 "$h/verify.py" "$w"
bash "$h/moves.sh" "$w"
bash "$h/run.sh" "$w" "$h/Parse.cod" --lower
bash "$h/run.sh" "$w" "$h/Parse.cod" --run
```

The build reassembles the private migration, mixed-owner and field changes and the earlier identity control. It builds a seed-translated booter and a separate seed-translated checker. Neither is installed. The checker borrows token and diagnostic routines, the small independent return check and byte I/O from [singleton-choice](../singleton-choice/checker/). The invocation code is in [body.cod](checker/body.cod). The runner supplies the client first for original byte coordinates and the selected Relay source second. Set `RELAY` to try another implementation of those signatures.

To see the distinction between the two stages, run these expected rejections separately.

```sh
"$w/base/build/bin/cod-booter" --check-declarations "$h/Roots.cod"
sed 's/flag,d,d/flag,d,r/' "$h/Roots.cod" > "$w/Bad.cod"
echo 'func later() -> UInt64 { return (2:Int64) }' >> "$w/Bad.cod"
bash "$h/run.sh" "$w" "$w/Bad.cod" --lower
```

The first stops reading Relay at 1:42, code 20. The second rejects at Bad 36:42, names output component one, and points to L at 31:46 and R at 33:46. It retains the later mismatch at 48:33. The checker emits no module. The driver exits 8. After the last consumer exits the directory named by `w` can be retired.

## What establishes agreement

The reference is [#72, Structural parameters for an invocation](https://github.com/e-wrks/cod-lang/blob/dbabedfa4fc0408668c0f6316dc3a81edd1cbfa4/spec/Calls.md#structural-parameters-for-an-invocation) and [Forwarding the invocation contract](https://github.com/e-wrks/cod-lang/blob/dbabedfa4fc0408668c0f6316dc3a81edd1cbfa4/design/ActionReceiverConstraints.md#forwarding-the-invocation-contract), following the [#77 examples](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7819887042) and [cost comparison](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7819076625). The underlying controls use [v0.4.0 Calls, Callable selection and storage](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage) with the [#82 declaration spelling](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/Source.md#generic-clause-introducers).

1. Read both declarations, checking references against the written kinds and repeated signature parameters. Neither declaration mentions the application types. Each actual action names its public invocation contract once. No relay call specifies any pack.
2. Each application gets a fresh substitution. The first action fixes the ordered input correspondence, invocation labels, authority, family, departure and receiver placement. A result component refers back to an input position. The other action in the same application must agree at each component. The same check applies when assigning to a declared client. Private receiver binders and future actual owners cannot change the correspondence.
3. Only after admission, share a procedure for the same helper and public signature up to the outer owner argument. Copy the helper's actual body. Leave the argument expressions, selector value and invocations in the client. A body edit that emits 80 runs twice on a double relay. Reversing just the two returns exchanges the Parse traces. The prepared actions retain their individual receivers.

The [replay](verify.py) exercises 15 native controls and 235 comparisons via the checker in each of declaration checking, provider generation and hosting. It also runs 128 independent paired executions and 37 separate lowering checks. Rejections check for no provider files. The checker only recovers the established trailing simple typed return control. Errors arising later in the booter refer to the generated module.

| Observation | Result |
| --- | --- |
| Both Roots readers, either preparation order | A write of 41 through x leaves the results (41,31) and (31,41). Reversing the inputs exchanges these. In a shared store z retains 43. |
| Two public orders × two independent private permutations per reader × LL, LR, RL, RR on each side | All 128 pairs execute independent double relays. With one additional unread choice, 32 agree and 96 fail at admission. The finite owner model would hide 96 on a shared store or 16 with unordered dependency sets. |
| [Parse](Parse.cod), inferred, positional and reordered named calls | The marker 70 precedes both receiver entries. Step 1 gives offsets 1 and 6. Step 7 gives 7 and 12. The two source loans see 67 and 71 after writes. The trees see 53 and 59. Reversing the declared Parsed parameters and their uses together preserves the observations. A client expecting the old order rejects. |
| [Movement](moves.sh) | Six observed large moves per width, across two selections. Grow g before invocation and s and n2 after both receipts. Only these regional widths vary, 32 and 64 bits. Both traces and all mutation checks hold. |
| [Empty packs](Empty.cod), [supply](Supply.cod) and [failure](Fault.cod) | No owner argument arises from UInt64. An extra slot rejects. Installing bias 9 after preparation gives 50. Omission fails at use. The checked departure gives 70,41,90,91 including one cleanup. Removing the catch rejects. |

## Contextual introducers

The [first comparison at ee05e3d](https://github.com/e-wrks/cod-seed/tree/ee05e3df64253d868d62d450fe55bae9e601d4af/workloads/level-3/invocation-kinds) compared raw tokens across the clause introducer. Changing only the right Parse action to `forall [` stopped selection at 34:54. Two independent double relays produced two copies. Mixing the spellings in Roots masked the component conflict. A name spelled `forall` could also collide with the introducer in a duplicate check.

Under [#82 Source, Generic clause introducers](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/Source.md#generic-clause-introducers), the owner comparison now starts after the introducer. Admission and specialization share the same input, result and ordered role checks. Only name positions participate in duplicate checks. The original spelling remains in the source and in copied signatures.

The `introducers` checks in [verify.py](verify.py) add four direct and 49 checker cases per command. All four combinations of `∀` and `forall` give the original Parse traces, including when edited directly after lowering. Independent double relays of left and right share one procedure while still invoking the two different receivers. The Roots relays still require two procedures. Mixing those results reports component one at 36:42 and retains the later error. Public label R and helper parameters W or M can each be named `forall` under either spelling. Changing just one public name, changing authority or order, or actually repeating a name still rejects. No additional per-site storage is required.

## Cost and boundaries

The two kinded declarations together cost 14 lines and 534 UTF-8 bytes, once. The matching [handwritten helpers](Written.inc) take 1,194 bytes for four Roots procedures and 642 bytes for two Parse procedures. Each client below includes its selection line. The complete handwritten modules use local helpers and omit that line.

| Module | Client bytes | Copies | Generated helper bytes | Closed bytes | Handwritten bytes | Object .text bytes, each |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Roots | 2,119 | 4 | 1,242 | 3,372 | 3,263 | 12,095 |
| Parse | 3,213 | 2 | 666 | 3,863 | 3,808 | 19,391 |
| Empty | 555 | 1 | 134 | 664 | | |
| Fault | 806 | 1 | 164 | 945 | | |

The object sections have equal lengths with different bytes. No speed claim follows. The comparison adds 368 lines of CoD to 121 reused lines. Its scratch uses one shape of eight UInt64 indices and four further indices per client token slot, plus the source and token buffers. The checker scans earlier names and previously emitted shapes linearly. It reserves 16,384 input bytes and 4,096 token slots including the end marker. This is small-input trial code.

* The [earlier projection](../action-invocation-and-dispatch/README.md#how-much-can-a-relay-promise) admitted one identity body. The [written bounded relay](../singleton-choice/Compare.cod) names one niladic loan result. The [old imported identity](../singleton-choice/Identity.cod) still handles Empty and Fault but rejects Roots at 34:21. The current comparison checks the repeated result before copying either body.
* [Provider](Provider.cod) can publish the concrete declarations. [RelayClient](RelayClient.cod) stops at 2:14 on the action formal even when its body simply returns x. The native reader needs structural parameters and the imported path needs the complete scoped contract before this could replace the separate checker.
* A correct explicit local action copy from d passes admission but stops at native generic instantiation. Binding the receiver directly works. Handwritten concrete procedures reject incompatible components independently. A choice between two different method entries with the same public dependencies can be prepared. Invoking that choice hits the existing common-entry limit. The two Parse instances share one entry and carry different state.
* The checker assumes the shown two selected exports, one client procedure with unique action names, simple flag arguments, local nominal spellings and unshadowed roles. It handles a niladic scalar or one view input with distinct roles and a nominal result with ordered dependencies. It supports one named checked departure or none. It relies on the booter for receiver matching, body checks, lifetime and actual invocation. It does not establish arbitrary imports, overloads, generic body soundness in isolation, competing orders, implicit kinds, general variadics or new dispatch semantics.
