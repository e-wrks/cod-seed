# Which token reaches the fallback?

[Fallback.cod](Fallback.cod) is the complete [draft #72 caller at 1ff0aa0](https://github.com/e-wrks/cod-lang/blob/1ff0aa0ede399ae1926e9c6bf06fe0a48b6d3994/design/ActionReceiverConstraints.md#which-token-reaches-the-fallback). [Earlier.cod](Earlier.cod) and [Reduced.cod](Reduced.cod) preserve the [#77 inputs and acceptance](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7839224354). The governing v0.4.0 rules are [Explicit tail transfer](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/ResultsAndCleanup.md#explicit-tail-transfer) and [Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#incoming-bindings-and-checked-departures).

The saved probe reports nine to the installed rejection body. The first formal of attempt is the callback supplied by demo. Its argument records the offending token. The replacement reads the current token when that callback enters recover. The replacement stays in demo throughout.

## Timing

Zero prints 20 from cleanup and then 0. It never enters the replacement. On nine, 29 marks cleanup and 30 marks entry to recover.

| Edit | Ordinary return | Explicit transfer |
| --- | --- | --- |
| Five outside | 30 29 909 | 29 30 905 |
| Eight outside | 30 29 909 | 29 30 908 |
| Add seven to the replacement with five outside | 30 29 916 | 29 30 912 |
| Cleanup returns 42 | 30 29 42 | 29 42 |

The ordinary callback sees nine and finishes before cleanup. Transfer prepares the same argument, drains the departing activation and restores the earlier token before running the callback. Cleanup can replace the ordinary result or cancel a pending transfer. In the cancellation control, the equal answers conceal whether the replacement ever ran.

[calls.py](calls.py) crosses both evaluation forms, both outer quantities, both replacement methods, cancellation and a separate replacement owner. Another trace marks Probe with 11, the callback with its prepared argument and the replacement method with 31. A cold caller prints seven alone. The full input invokes the same saved probe on zero and nine. The first invocation bypasses the callback. The second enters it exactly once except on cancellation of transfer.

## Supply at the callback entry

The installed pair and the [a2499c0 private baseline](../handler-order/README.md) both reject the reduced ordinary call at 10:15 without five. They check the callback against the caller's surroundings. They do not credit the receiving procedure's installation at the only entry to nextStep. With five, the ordinary and transferred cases already execute correctly.

The [private candidate](compiler.patch) checks the local invocation sites before deciding what the caller owes. It admits Reduced unchanged and gives 909. Without any outer token, the full ordinary version gives 20, 0, 30, 29, 909. The full transfer still fails at 37:1 and the reduced transfer at 10:15. That distinction holds even when the deferred block would cancel the transfer on this input.

| Callback uses | No outer token | With five |
| --- | --- | --- |
| Ordinary call on four followed by an ordinary call on nine | 409, 909 | 409, 909 |
| Ordinary call on four followed by transfer on nine | Reject | 409, 905 |
| First visit inside a block supplying nine, second visit after the block | Reject | Visits 1 and 9, then 905 |
| Conditional transfer on one, otherwise ordinary call on nine | Reject in either caller | 105 or 909 |
| Both branches covered, with ordinary calls | 109 or 909 | 109 or 909 |
| Callback reads a separate fee as well | Supplying only fee six gives 915 | Supplying only five fails |

For the mixed ordinary and transfer pair, eight outside gives 409, 908. Earlier use does not settle the requirement for the second entry. A renamed reference to the same module symbol gives 909 without an outer supply. A second module declaring the same spelling still needs its own installation. Supplying that one with five gives 905.

**Published requirement.** A replacement returning three under NeedsToken still requires a surviving token on transfer. A fresh presentation of the constant receiver under an empty cap gives 903 in both orders without five. Removing the call of q from recover has the same numerical result. The installed empty-list variant stops earlier at 32:46 on the call of recover. The private cap version executes the real selection.

## The bounded proof

Only SymbolicBindingChecking changes. In the existing pass for one canonical scalar requirement, the checker accounts for references by resolved formal identity. It counts a direct invocation as covered only when completion and the active installation prefix establish a live supply. For a call inside an installed synchronous exit, the prefix must already cover the installation of that handler in the receiving callable. Moving the token installation below the handler retains the conservative rejection without an outer token.

The checker credits a local supplied body only for a single first here formal with at least one witnessed use and no outstanding references. A transfer, an uncovered alternative, forwarding, deferred use, an unused formal or an additional here formal receives no new credit. Ordinary fallback to a caller supply remains available. A transfer needs a supply that survives retirement.

This proof does not cover a separate read by demo, the preparation of another ordinary argument, an earlier read by attempt, or the needs of a sibling overload. Each has its own negative and supplied control. A two-method fee family requires token in either declaration order even though only its Boolean overload reads it. The [Owners control](../../level-2/callback-transfers/Owners.cod) retains the live formal target and returns 41 at both backing widths. Substituting the departing invocation's lexical word still fails at 12:40. Only the generic declaration introducer changes for this historical control in private builds.

**Bounds.** The comparison keeps the callback first. Moving it after the action is a separate installed source stop at 19:69. The [earlier reported capture and action-transfer stops](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7839224354) remain outside this comparison. A repeat with explicit successive installations of five, eight and five works. Moving the middle callback creation into a nested full scope still encounters a conservative supply stop at the final demo call. This patch leaves the existing immediate caller-scope check, imported summaries, control representation, lifetime checks and lowering in place.

## Costs and independent replay

The coverage table uses one UInt64 per syntax row for the current scalar requirement when the module has an active local here call. The extra traversal is linear in syntax rows plus the resolution and prefix walks for direct uses. No callback state is saved at runtime. GNU size measured 130,612,773 bytes of compiler .text before the correction and 130,692,853 after, a growth of 80,080 bytes. This excludes path-dependent diagnostic strings.

[costs.py](costs.py) compares the ordinary and transfer callers with matching outer supplies. Their object .text sections remained byte-identical across the two private builds, at 7,787 and 7,983 bytes respectively. The covered ordinary caller without five takes 7,579 bytes. The independent replacement owner gives 8,155 and 8,367 bytes. Each linked program makes two regional reservations totaling two bytes.

Use the installed 1259b0c pair, matching SDK and GNU binutils. Start from the repository root with a free private build lane.

```bash
set -eu
h=workloads/level-3/fallback-entry
w=$(mktemp -d /ws/EvtWorks/cod-stages/fallback-entry.XXXXXXXX)
bash "$h/prepare.sh" "$w"
bash "$h/replay.sh" "$w"
```

The serial builds compare generated providers. The trusted translator builds the private booter. No successor self-build or installation is involved. The scratch directory retains the sources, object files and per-command results.

[check.py](check.py) exercises both installed stages, the unchanged private trial and the candidate. Fourteen previously rejected ordinary cases now run among 136 paired private inputs. The candidate also repeats the earlier handler-order and cap-handler private checks. The [37f903d replay](https://github.com/e-wrks/cod-seed/tree/37f903d43d094c92318100aeb341b2cdd17a8be8/workloads/level-3/fallback-entry) covers 2,232 commands, with 744 each for declaration checking, provider generation and hosting, plus 13 linked executions. Rejected cases must have the expected location and reason and leave the provider directory empty.
