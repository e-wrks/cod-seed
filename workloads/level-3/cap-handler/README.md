# Which activation receives the rejection?

[Attempt.cod](Attempt.cod) is the complete [draft #72 caller at 6a5bc29](https://github.com/e-wrks/cod-lang/blob/6a5bc29f757aa356b024e5ac2e6dc46fdeeaaa70/design/ActionReceiverConstraints.md#which-activation-receives-a-rejection). [Earlier.cod](Earlier.cod) is the exact [#77 installed control](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7837793105). The two questions are whether the receiver satisfies its published ceiling and which live installation covers a particular call. See [draft Calls, invocation through a cap parameter](https://github.com/e-wrks/cod-lang/blob/6a5bc29f757aa356b024e5ac2e6dc46fdeeaaa70/spec/Calls.md#head-prerequisites-and-implementation-environments) and [v0.4.0 Calls, Bottom-returning here symbols](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#bottom-returning-here-symbols).

The client constructs Probe and Attempt before installing a handler. Each entry to Attempt reads the current tag into a local, installs a synchronous exit and calls the saved step. An outward return completes the activation that supplied the handler. A normal zero continues through the addition.

| Call | Observed result | What it checks |
| --- | ---: | --- |
| Attempt on a miss | 41 | The inner destination abandons the pending addition |
| Attempt on a hit | 1 | Zero is a successful result |
| Attempt on a miss after a tag write | 43 | This invocation supplies its own tag |
| Saved Probe directly under demo's handler | 99 | The previous installation is active again |

Removing the additions gives 41, 0, 43, 99. Always returning zero gives four ones. Replacing the final use with seven works without the outer handler. Stopping before all invocations prints seven alone.

## Native comparison

The private booter reconstructed for [cap reentry](../cap-reentry/README.md) runs the draft input unchanged. No additional patch, generated wrapper, per-cap specialization or control mechanism is needed. The checked call to the parameter contributes the substituted ceiling. The existing symbol checker keeps the defining identity and kind for each requirement. The ordinary synchronous invocation path supplies the active return destination and unwinds the intervening calls.

* One run invokes test under Ordinary and reenters itself to invoke the step under Reader. Removing the installation inside Attempt rejects the unused Ordinary presentation at 29:5, with the cap declaration at 5:1, even when demo already supplies reject. Presenting the receiver afresh under Reader lets the first miss return 99 from demo. The pending print never publishes an Attempt result.
* Removing demo's installation leaves its last call uncovered at 38:15, including when the Probe body always returns zero. The diagnostic identifies the canonical reject declaration. A Reader with an internally covered body still needs an installation at invocation. Replacing the helper body by a constant instead prints 0, 0, 0, 1 without a handler. It invokes no receiver.
* Repeating four attempts across all 16 hit and miss schedules checks tags 51 through 54 on independent activations. The same schedules with fresh Reader presentations check that the first miss abandons demo. Reusing demo with three different outer return values yields 81, 82 and 83 after the three local observations each time.
* A separate supplier, intercept, runs the same saved probe under 77. Its return leaves the next call under 99. Without demo's installation the later call rejects at 43:15, even though intercept installed a handler earlier. The always-successful version gives 1, 1, 1, 2, 1 and rejects the same missing requirement.
* Both symbol selection forms work when the installation uses a rename of the original declaration. With a second module declaring the same spelling, the outer call lacks the original symbol and the inner installation fails to satisfy Ordinary.

## Cleanup and kinds of supply

[handlers.py](handlers.py) adds a deferred 10 to run and a deferred 20 to Attempt. It declares a Traced cap permitting print for that presentation. The observed sequence is

```text
10 20 10 41
10 20 10 1
10 20 10 43
10 99
```

The first 10 comes from the run around the child. Attempt drains next, then the outer run. Only then does the print receive its argument. In the historical direct test control the outer 10 is absent. Letting the first miss leave demo instead yields 10, 20, 10, 99 with no pending print. Changing the installed body's returned amount by four changes 41 and 43 to 45 and 47 with the same cleanup order.

The command's built-in print also runs with the trace annotation omitted in this profile. That observation alone cannot demonstrate enforcement of an arbitrary immediate procedure requirement. The comparison therefore also makes the deferred print in run read an independent UInt64 symbol, stamp.

| Change | Private observation |
| --- | --- |
| Allow stamp at the Attempt boundary and supply ten in demo | Full cleanup trace above |
| Omit stamp from that ceiling while supplying it around the unused presentation | Rejection at 33:5 |
| Supply thirty inside Attempt instead | 30, 20, 10 before each of 41, 1 and 43, then 10, 99 |
| Leave stamp missing or let it expire before the call | Scalar supply rejection even with reject installed |
| Omit only reject | The diagnostic identifies the missing here symbol |
| Stop after construction | Seven alone without a stamp |

Another Reader contract explicitly requires both reject and stamp. Probe returns the current stamp on a hit. Thirty inside and ten outside produce 41, 31, 43, 99. All hits produce 31, 31, 31, 11. Removing one supply at a time reports the missing kind. The scalar remains required even if the implementation returns zero instead of reading it.

## Limits

The working expiration test ends the supplying activation. A nested double-braced block containing a here installation reaches the earlier installation check at 31:9, before expiry can be tested. The private bind_exit_installation currently requires the immediate scope to be the callable. A scalar installation in that block does reach the later expiry check.

Reading reject as a value stops at 37:12. Trying a scalar write to reject stops at 30:23 with an unrelated owning-initializer diagnostic. A separate named procedure symbol mark invoked inside a deferred print reaches a scoped procedure limit at 15:34 in both standalone commands and native lowering code 1 at 15:27 in hosting. The corresponding installed locations are 13:34 and 13:27. That experiment supplies no positive evidence for arbitrary procedure symbols. No direct lexical access, export, transfer or handler capture change was attempted.

## Cost of one helper

[costs.py](costs.py) reuses the reentry observer. Each of the seven linked executions reserves two regional allocations totaling 25 bytes. The table gives GNU size `.text` on the client object. The linked runs verify the printed results separately.

| Program | Lines | Bytes |
| --- | ---: | ---: |
| Installed control | 37 | 6,771 |
| Private concrete Reader helper with direct test | 39 | 6,771 |
| Two concrete helpers | 42 | 7,619 |
| Generic draft caller | 39 | 7,267 |
| Generic with both deferred markers | 41 | 8,243 |
| Markers with locally supplied stamp | 44 | 8,531 |
| Generic plus intercept | 44 | 8,563 |

In the generic object five direct sites call a single 343-byte run. The two concrete helpers each take 343 bytes, with two and three sites respectively. The shared object saves 352 bytes including alignment. It uses 496 more bytes than the direct outer control. The comparison covers local niladic UInt64 calls in one live owner.

## Installed comparison

The installed 1259b0c stages use the explicit incoming lists, a concrete run for Probe and direct calls of test. Both also run [the earlier Active control](../../level-2/callback-transfers/Active.cod) with a procedure as supplier. The literal cap input stops at 4:5 on those installations. The previous private compiler at c5b4b2b stops at 13:12 on the abstract invocation.

The separate direct field observation remains open for lexical access review. [Design's installed run](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7837793105) passed declaration checking and provider generation with self.tag read directly in the handler, then exited 139 in hosting. This replay always uses the named tag. No intervening change to that field occurs between installation and rejection. The test establishes no equivalence when a later write is possible.

## Independent replay

Start from the repository root on a free private build lane with the installed 1259b0c pair, pinned SDK and GNU binutils.

```bash
set -eu
h=workloads/level-3/cap-handler
w=$(mktemp -d /ws/EvtWorks/cod-stages/cap-handler.XXXXXXXX)
bash "$h/../cap-invocation/prepare.sh" "$w"
bash "$h/replay.sh" "$w"
```

The private builds run serially and compare generated providers. They reuse the earlier compiler sources without a successor self-build or installation. The scratch directory retains generated inputs, logs and linked traces for review.

The replay checks 5,058 commands plus 31 linked runs. These include 840 handler commands, 2,256 reentry and two-charge commands and 1,962 agreement, forwarding and admission commands. Each comparison checks declarations, provider output and hosted behavior. [check.py](check.py) requires an empty provider directory on every rejection, verifies the canonical symbol on missing destinations and checks the related declaration on inadmissible cap presentations.
