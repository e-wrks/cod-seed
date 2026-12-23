# Cleanup, handlers and exception custody

[Prepared](../workloads/level-2/loan-forwarding/Prepared.cod) defers a call
with a value and a loan. The owner grows and the target changes. The call
gives `9 17 47` while a block reading both arguments on exit gives
`9 47 47`. Resolving both forms at registration or both at exit loses one
of those results.

[CoD v0.7.1 defer contexts](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#contexts-for-deferred-declarations) ·
[Pending failures](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#deferred-failures-and-return-state) ·
[Exception custody](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#exception-ownership) ·
[Construction and propagation](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#exception-construction-and-propagation)

## Three independent pieces of state

H-539 through H-541 require result replacement, positional handling and
a FIFO of escaping deferred failures. A single last-error slot loses the
first of two failed closes. Processing those failures as a stack would
let the handler see the most recent failure first.

| State | Update | Consumer |
| --- | --- | --- |
| Successful registrations of the full scope | Append after [preparation](CallEntry.md) succeeds, once per occurrence | Drain in reverse registration order while resources remain live |
| Ordinary completion | Retain the result, prepared transfer or escaping body exception through local cleanup | A successful replacement supersedes it. A locally recovered failed preparation can leave it intact |
| Pending deferred failures | Append in arrival order, even when a result is pending | Visit the incoming queue oldest first at each registered bodyless handler |

Check the targeted cleanup scope in source, including unreachable code.
Reject registration into a drain already in progress. A nested full scope
has its own context. Keep registration multiplicity independent of source
site count. One loop can register the same block twice.

For the [bounded source check](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/DeferredExecutionChecks.md#bounded-source-check-contract)
carry the current cleanup scope and enclosing drain site through the
source walk. A plain deferred call prepares operands in the current
context. Visit a deferred block, its catches and its finally under the
delayed context. A callable body or a new full scope has its own drain.
Check incorporated bodies even when unused. A query suppresses execution
but cannot conceal an invalid declaration. Point to the inner registration
and the enclosing drain. This pass needs no runtime flag and cannot
establish the separate proof about escaping checked failures.

An attached catch handles its own deferred body's failure. A bodyless
handler considers the queue at its position, leaves unmatched errors pending
and cannot catch its own newly escaping failures on that visit. Its finally
runs once, including on an empty visit. Prove that no checked deferred
failure remains after the applicable handler pass.
The booter groups demands by defining module and exception category.
Within a group, reuse completed answers for the same registration prefix
and resume a suspended proof at its dependency. A proof for one arm cannot
cover another arm that reaches the failure without the required handler.

A successful replacement clears the previous ordinary completion and
releases abandoned resources. It leaves unrelated deferred failures intact.
An escaping ordinary exception can cancel a return. A later catch cannot
revive that return. Evaluate `if returning` at the point reached. Only its
bare form matches a [pending transfer](Results.md).

At delivery, a residual queue produces one `UnhandledDeferError` retaining
the ordinary body exception separately if present. With an empty queue,
propagate a surviving body exception unchanged or complete normally,
including entry of a surviving transfer. A handler for the completed
aggregate cannot serve as a handler for a checked failure during the drain.

Construct a [fresh aggregate region](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/ExceptionControl.md#region-and-members-of-unhandleddefererror)
only when needed. Its array retains the original members and their owners.
Registration can fail for its own record. Never require reservation for
a hypothetical later aggregate. If [publication fails](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/ExceptionControl.md#when-a-defer-pass-cannot-publish-its-aggregate)
after the drain, report the allocation or extent failure to the enclosing
handler and release all unpublished obligations exactly once. This is
distinct from successfully aggregating a member that reports exhaustion.

## Defer destination and repetition

The supplier below prints 73 before either deferred print of 95. Change
only the callback braces to `once() {{ ... }}` and the order becomes
**95 95 73**. The same loop registers twice in both programs.

```cod
default UInt64
using symbol "std:io" @print
proc once(here body() -> void) -> void { body() }
proc demo() -> void {
    once() {
        for (i in 0 .. 2) { defer { behave @print(95:UInt64) } }
    }
    behave @print(73:UInt64)
}
demo();
```

**Which full scope drains the action?** Use the lexical scope and checked
callback attachment. A direct registration in a single-brace `here` body
belongs to the supplier's nearest enclosing full scope, including through
forwarding. A single-brace loop body shares its enclosing scope. A
double-brace callback or an intervening `{{ ... }}` drains its own
registrations before it exits.
Apply CoD v0.8.2 [callback scope](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#effect-installations-in-here-callbacks)
and [loop body scope](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#loop-body-scope).

**Can the site register again in that activation?** Use this answer to
choose fixed or per-visit record storage. A full scope entered afresh on
each visit can have one fixed registration per activation. A loop inside
that scope can still register many actions with the same drain. Decide
the destination independently of repetition and the form of `defer`.

* In the booter, use [name resolution](../booter/cod/semantics/NameResolution.cod)
  and [completion checking](../booter/cod/semantics/CompletionChecking.cod)
  to establish the destination once. Use it for collection of failures,
  `record_registration` and [callback planning](../booter/cod/object/HereObjectPlan.cod).
  Borrow the supplier's head cell only for registrations that reach that
  drain. Preserve local captures for work that runs in the callback.
  Check access, lifetime and [symbol supply](CallEntry.md#effect-supply-for-defer)
  where each operand or body actually executes.
* Reuse the [existing registration and drain](../booter/cod/object/ModuleLowering.cod)
  for both forms. Prepare call arguments at registration and evaluate
  deferred blocks at drain. Link an entry only after preparation and
  record acquisition succeed. A failed second registration leaves the
  first pending. Drain fixed and repeated entries together in reverse
  registration order. Release each dynamic record once, after its last
  use, including any pending failure. Preserve the [checks on an active drain](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#contexts-for-deferred-declarations).
* The [trusted seed](../seed/lang_llvm.hh) already carries a supplier
  destination and distinguishes fixed from repeated records. Keep its
  execution as a comparison under the same [registration rules](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#deferred-registration-and-execution).

**Implementation.** The booter records `supplier_defer` when resolving
the action, before entering any delayed code. An intervening full scope
has already cleared the supplier attachment. In a callback, a local
registration and its destination must belong to the same outline.
Only a supplier registration needs its head cell, and only the delayed
body of that registration can use the supplier's frame directly.
[The two reads](../workloads/level-2/installation-scopes/README.md#which-scope-runs-the-work)
in one callback observe 41 before leaving the nested scope and 43 after
the supplier's write. Both use the same source binding.

### Effect supply during cleanup

Suppose a supplier installs 73 for `@units`. Inside a `try`, a loop
registers `defer { behave @print(@units) }` twice, then the supplier
installs 78. The catch handles a failed registration. If both succeed,
the blocks print **78 78**. If the first fails, neither block runs. If
the second fails, the first block still prints **73**. Removing 73 now
requires an incoming binding even though the normal path installs 78.
The same outcomes hold for two visits to a single-brace `here` body.
The [registration observer](../workloads/level-2/installation-scopes/observe_defer.c)
can select either failure.

For [delayed uses](CallEntry.md#effect-supply-for-defer), reuse the
[checked destination](#defer-destination-and-repetition) and the existing
[per-symbol join](CallEntry.md#effect-supply-at-joins). A binding in the
owning scope or a still-active ancestor can prove availability throughout
the drain. A receiver's temporary binding can supply an argument in a
single-brace callback but expires before the supplier drains. Restore
inner full scopes before checking subsequent actions.

### Pending actions across control transfers

In [Units.cod](../workloads/level-2/installation-scopes/Units.cod), replace
the body of `demo` with the following. Keep the calls in false, true order.

```cod
try {
    defer { behave @print(@units) };
    if (flag) { return }
} finally { effect @units <- 78:UInt64 };
behave @print(91:UInt64)
```

Expect **91 78 78**. Both paths run the finalizer before the procedure
drains. Only the false path reaches 91. Install 82 just before printing
91 and expect **91 82 78**. A proof of availability leaves the choice
of the live binding to execution.

**Carry each successful registration along the checked control flow
until its owning scope drains.** Reuse the [per-symbol proof](CallEntry.md#effect-supply-for-defer)
and the queue's branch choices for lifetime and supply. Share the existing
pending list for actions with a common continuation and drain. When
paths split, follow each successor separately and merge at its checked
destination. A proof on one path cannot discharge an obligation on
another. This needs no separate control-flow graph or per-visit expansion.

* Carry registrations from the protected body and reached handlers
  through [`finally`](https://github.com/e-wrks/cod-lang/blob/v0.8.2/design/ExceptionControl.md#expression-oriented-control),
  including pending returns and failures. Credit an installation only
  after it succeeds. On normal completion of the finalizer, resume each
  arrival at its own destination. A replacement takes its own route.
* Keep actions registered **inside** the finalizer separate until their
  destinations are known. Move the registration above into `finally`
  and put the only installation after the try. The true path now needs
  an incoming binding. On each path that skips the installation but
  retains the action, prove supply independently. See the
  [return, throw, break and scan controls](../workloads/level-2/installation-scopes/README.md#actions-registered-during-cleanup).
* In a [case](https://github.com/e-wrks/cod-lang/blob/v0.8.2/design/DomainLanguageDesign.md#case-expressions-and-branch-local-variables),
  `fallthrough` resumes the scan after cleanup. Include pattern misses,
  declined guards and a reachable unmatched end. A case `break` goes
  to the case exit. A single-brace arm can register a read supplied
  by the next matching arm or after the case. A double-brace arm drains
  and restores its bindings before scanning resumes.
* Use the same rule for repeated registrations. A failed attempt adds
  no action. Earlier successes still need supply on that failure path.
  The [two failure controls](../workloads/level-2/installation-scopes/supply.py)
  exercise both a range and a supplied group. See CoD v0.8.2
  [call-path binding checks](https://github.com/e-wrks/cod-lang/blob/v0.8.2/design/SymbolicDynamicScope.md#call-path-binding-checks).

**Earlier coverage.** The [f98c058 first booter](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/semantics/SymbolicBindingChecking.cod#L587-L606)
rejects the missing binding for an action registered during a pending
return. It still requires an extra incoming binding for the opening
example. The same limit affects a wildcard arm that registers the read
and falls through to a wildcard installing 78, and a single-brace arm
that registers the read and breaks to an installation after the case.
Both should print **91 78 91 78** with the final print of 91 in place.
The trusted seed ran these two cases and both versions of the opening
example with the expected traces. The first booter matched them with
an outer binding of 65 and a final read of 65 in that caller.
For repeated registrations the booter still requires a surviving
binding when only later installations might supply them.

**Checked destinations.** The [scalar supply walk](../booter/cod/semantics/SymbolicBindingChecking.cod)
links each registration once for the current symbol and drain. Each link
records the destinations on which the action can still lack supply.
A following statement redirects only normal continuation. A case
consumes scans and breaks. A finalizer can replace any pending exit.
An action registered there inherits the earlier destinations only on
normal resumption. A full scope checks its own chain before restoring
the entry bindings.

A common checked handler can discharge a failure independently of an
open failure before registration. If checked arrivals disagree about
the handler, keep the outstanding requirement. Merge exits and actions
from handlers after processing sibling catches. This preserves a failure
inside a handler for its enclosing context. The
[controls](../workloads/level-2/installation-scopes/README.md#pending-actions-at-control-destinations)
exercise both registrations preceding cleanup and new ones during cleanup.

### Pending actions in loops

Use [Units.cod](../workloads/level-2/installation-scopes/Units.cod) with
`using "std:exceptions" OutOfMemoryError` and this body for `demo`.
One successful visit leaves a read pending even if the next registration
fails.

```cod
try {
    for (i in (0 .. 2)) {
        defer { behave @print(@units) };
        continue
    }
} catch (err:const OutOfMemoryError) { behave @print(86:UInt64) }
finally { effect @units <- 78:UInt64 };
behave @print(91:UInt64)
```

The finalizer supplies every read. Move the installation to just after
the loop **inside** the protected body and a failed second registration
skips it. Replace `continue` with `break` there and this loop cannot
attempt a second registration.

Call `demo(true)` once under an outer binding of 65 for `@units`.
Select each failure with the
[registration observer](../workloads/level-2/installation-scopes/observe_defer.c)
as in [supply.py](../workloads/level-2/installation-scopes/supply.py).
These traces stop at the end of the call.

| Installation and transfer | Success | Fail first | Fail second | Needs incoming `@units` |
| --- | --- | --- | --- | --- |
| In `finally`, continue | 91 78 78 | 86 91 | 86 91 78 | No |
| After the loop inside `try`, continue | 91 78 78 | 86 91 | 86 91 65 | Yes |
| After the loop inside `try`, break | 91 78 | 86 91 | 91 78 (no second attempt) | No |

**Reuse [pending actions](#pending-actions-across-control-transfers)
on the [loop edges](CallEntry.md#effect-supply-on-loop-edges).**
For each registration site, canonical symbol and [owning drain](#defer-destination-and-repetition),
track whether earlier work can still be pending and whether the symbol
is supplied on those paths. Merge entry and reachable back edges
until those facts stop changing. A path with no occurrence contributes
`Unreached` for that action alone. Zero visits preserve actions registered
before the loop.

Check [argument preparation](CallEntry.md#effect-supply-for-defer) at
each reached registration. On failure of preparation or record acquisition,
carry the previous obligations into cleanup or the handler. Add the new
action only on success. A break can prevent another visit while leaving
work from an earlier site or enclosing loop pending. Prove supply on
every route carrying that work to its drain. Execute the distinct runtime
entries in reverse registration order. The proof needs no visit counts,
loop unrolling or changes to the records.

**Earlier coverage.** At [f98c058](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/semantics/SymbolicBindingChecking.cod#L473-L489)
the trusted seed and both booters agree on the table with 65. Without
it both booters require incoming supply in all three cases. The sequence
excludes repeated sites from the pending list.

**Repeated registrations.** A successful action can reach the next visit
on a normal step or a surviving continue. Under the
[loop installation rule](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#loop-body-scope),
a visit cannot change the enclosing supply. Adding the unsupplied
destinations of the next visit once therefore closes this set. Include
failure before a later success, even at the same site. A local break
consumes only the current loop's exit. Separate sites can still have
outstanding work before a break, as in the two-registration
[cursor example](../workloads/level-2/installation-scopes/README.md#pending-actions-at-control-destinations).

### Outward returns during cleanup

The pending return of 91 must be replaced by 17. Printing 71 proves that
the helper reached the installed exit. The next deferred entry must
already see 17.

```cod
default UInt64
using symbol "std:io" @print
here symbol @reject() -> ⊥;
proc read() -> void { behave @print(70:UInt64); behave @reject() }
proc demo() -> UInt64 {
    effect @reject = () => { behave @print(71:UInt64); return 17:UInt64 };
    defer read();
    return 91:UInt64
}
behave @print(demo());
```

Expect **70 71 17** for both `defer read()` and `defer { read() }`.
Apply CoD v0.8.2 [here exits](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#bottom-returning-here-symbols)
and [completion replacement](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#deferred-failures-and-return-state).

**Receive the call before resuming the drain.** For a [prepared invocation](CallEntry.md#receiving-deferred-calls),
reuse the ordinary destination checks in `propagate_invocation_failure`
within the same [delayed continuation](../booter/cod/object/ModuleLowering.cod)
as a block. Share the relevant part of `begin_delayed_action` and
`complete_delayed_action`. Suspend the current completion, classify the
fresh outcome against the [live activation](CallEntry.md#binding-availability-and-activation)
and resume the reverse scan through its existing edges.

* Honor the call's own destination first. Ordinary success resumes the
  suspended completion. Match a supplier's return or [explicit tail transfer](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#explicit-tail-transfer)
  at that supplier. Install the replacement before the next entry, clear
  any displaced body exception and release abandoned preparations once.
  Enter a surviving tail call only after successful cleanup.
* Carry a transfer to an enclosing supplier through intervening drains
  with its destination and payload intact. An exception escaping the
  single-brace body follows the supplier's live lexical failure destination.
  Preserve the exception and its owner along that route.
* Queue an ordinary failure escaping a deferred entry in arrival order.
  A replacement preserves unrelated queued failures. Keep the existing
  retirement of each fixed or repeated entry, releasing each dynamic
  record once after its last use.

**Coverage.** At [dde7bb2](https://github.com/e-wrks/cod-seed/blob/dde7bb2b3e6732cb7cfb4a3d774e66ad4131f4cc/booter/cod/object/ModuleLowering.cod#L16483-L16523)
both booters produced **70 71 91** for the prepared call and **70 71 17**
for the block. The ordinary call skipped the target check. The seed
stopped at the `here` declaration. Two further observations distinguish
the required paths.

* A procedure installs `@reject` returning 41, registers a deferred
  [return observer](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#inspecting-a-pending-return),
  registers `defer body()` and returns 99. Supply `{ read() }` as the
  `here` argument. Both booters delivered 41 to the caller but skipped
  the observer's `if returning (val x:UInt64)`. With `defer { body() }`
  it saw 41. Forwarding the result slot alone misses the local replacement.
* Have the installed body throw `IndexOutOfBoundsError` and register a
  matching `defer catch` before `defer read()`. Both booters let that
  deferred catch handle the exception. It must reach the ordinary catch
  around `demo()`. Move the throw into `read` itself and the deferred
  catch is the correct recipient.

**Implementation.** The [booter](../booter/cod/object/ModuleLowering.cod)
now surrounds prepared calls with the same delayed continuation as
blocks. Both resume the saved completion on success and retire the
record through the same edges on replacement or failure. The
[comparisons](../workloads/level-2/callback-transfers/README.md#receiving-a-deferred-call)
include a pending body exception replaced by 17 and a separate queued
failure that must still be caught or reported.

### Linking defer records

In the [LLVM command emitter](../booter/shared/native/llvm/cod_llvm_commands.c),
call `cod_llvm_supply_exception_site` after validating each of
`COD_LLVM_DEFER_RECORD` and `COD_LLVM_DEFER_FREE`. Either call into the
runtime can pull in the object that requires the [program's site function](../booter/shared/runtime/cod_lang_runtime.h).
The helper supplies it once per module. Keep this dependency with the
commands so every scope uses the same link path.

A fixed deferred print of 71 followed by a print of 73, `return;` and an
unreachable loop registering 95 must give **73 71**. The mixed drain can
emit a conditional free even when no allocation survives. Covering only
allocation misses this object. Check hosted execution and independently
link both bitcode and direct object output without an unrelated array
operation that might supply the function.

## Branch transfers through cleanup

Expect **19 91**. Only the false arm supplies `n`.

```cod
default UInt64
using symbol "std:io" @print
proc demo(flag:bool) -> void {
    val n <- case flag of {
        true -> { return; break }
        false -> { 19:UInt64 }
    }
    behave @print(n)
    behave @print(91:UInt64)
}
demo(false);
demo(true);
```

At 6e99350 both compilers count the dead break as a void result.
Replacing `return; break` with `try { break } finally { return }`
works on both booters. The seed still refuses. A reachable `break false`
conflicts with 19, while `break 23:UInt64` gives **19 91 23 91** on
the booters.

**Use the same control-flow and cleanup checks for branches and
[loops](#advancing-and-exiting-a-loop).** Follow each transfer to the
construct that consumes it.

* Check the test or subject, arm selection, guard, required preceding
  statements and payload evaluation. Keep checking names and operands
  in dead code. Exclude its transfers from [result joins](Results.md#proving-normal-completion),
  including transfers nested inside groups.
* An `if` passes on the selected arm's outcome. A surviving [case break](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Source.md#case-heads-and-control)
  completes its case. A `fallthrough` resumes the scan. Entry to the
  next arm can therefore occur even when the preceding arm has no
  normal tail. A full scope consumes its own returns.
* A `try` receives results from normal exits of its body and reached handlers.
  Run intervening [cleanup](#pending-actions-across-control-transfers)
  on each exit. A normally completing finalizer resumes the suspended
  outcome. A [replacement](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#deferred-failures-and-return-state)
  follows its own destination. A handler or finalizer can run after
  an abrupt body.

For the booter's [required procedure check](Results.md#proving-normal-completion),
prepare the next scan and the case successor separately. A nested
case supplies its own destinations. Summarize each finalizer under
its enclosing destinations before checking the protected body. Only
a resuming path keeps the previous destination. A replacement such
as a break can therefore cancel a return even when the return alone
would have left the result question open.

Store each handler's path and each finalizer's replacement in the
existing completion sites. A definite throw uses its selected handler
and the chain of finalizers up to the handler body's boundary. The
handler already accounts for its own cleanup. Missing evidence keeps
the path open. [The two-handler replay](../workloads/level-2/tail-transfer/missing.py)
checks both clause orders and a conditional return on the way to the
selected handler.

In the booter, apply the same reachability and replacement checks to
[breaks](https://github.com/e-wrks/cod-seed/blob/6e99350885460024daf24aff3168d04bcc2551d5/booter/cod/semantics/OperandChecking.cod#L21425-L21451) and [scans](https://github.com/e-wrks/cod-seed/blob/6e99350885460024daf24aff3168d04bcc2551d5/booter/cod/semantics/OperandChecking.cod#L20697-L20731)
before crediting [completion](https://github.com/e-wrks/cod-seed/blob/6e99350885460024daf24aff3168d04bcc2551d5/booter/cod/semantics/CompletionChecking.cod#L1873-L1924).
In the trusted seed, retain the parser's target for emission and use
surviving bare breaks for the [case result](https://github.com/e-wrks/cod-seed/blob/6e99350885460024daf24aff3168d04bcc2551d5/seed/lang_seed_bodies.hh#L1004-L1020).
Share these decisions with the existing consumers without another
control-flow graph or runtime state.

## Advancing and exiting a loop

In the [loop example](CallEntry.md#control-targets-in-loop-bodies), remove
the local and the 81 print. Use this loop before the final print of 91.

```cod
for (i in (0 .. 2)) { behave @print(i); break }
else { behave @print(82:UInt64); return };
```

Expect **0 91**, or **0 1 91** with `continue`. Only zero visits run
the [else arm](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#generator-and-loop-body).
With `(0 .. 0)` expect **82**. The transfer ends the current body path,
yet the loop can still complete normally even when the else arm returns.

**Keep two independent facts for each checked loop after intervening
cleanup.** Both can hold, as in `if (i == 0) { continue } else { break }`.

* Normal body completion and a matching `continue` reach the next test,
  range increment, cursor advance or producer handoff exactly once.
  Exhaustion after a visit reaches the loop exit.
* A matching `break` reaches the exit directly. Keep that destination
  even when no path advances. A return or failure follows its own route.
  If a finalizer replaces a transfer, count only the surviving outcome.
  Leave [pending defers](#pending-actions-in-loops) at their owning drain.

Use the resolved target in the existing result and completion checks.
Consume only transfers to this loop. A nested loop or case handles its
own local transfers. Keep the initial empty test separate from exhaustion.
Pass the advance and exit labels with their [active cleanup boundary](#local-transfers-in-callbacks-and-deferred-blocks)
to [lower_loop_body](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/object/ModuleLowering.cod#L5547-L5573)
and the seed's [emit_loop_body](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/seed/lang_llvm.hh#L8455-L8472)
for compact ranges too. Put the advance label before the existing
increment and comparison. Preserve both outcomes before restoring outer
labels. Reuse the existing control-flow walks and runtime representation.

**Coverage at f98c058.** Both booters accept the grouped example through
provider emission and fail bitcode and object emission. The seed marks
the reached exit unreachable. Inclusive ranges, stepped slices and
builtin arrays show the same loss. The [range result](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/semantics/OperandChecking.cod#L23778-L23803),
[completion check](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/semantics/CompletionChecking.cod#L1633-L1651)
and [seed loop result](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/seed/lang_seed_bodies.hh#L13445-L13472)
rely on ordinary body and empty-arm completion alone.

**Bootstrap implementation.** The booter records each loop transfer's
required statement prefixes in `ControlPrefix`. An earlier return in
an enclosing sequence can prevent a nested break from running. A sibling
arm need not complete for this arm to run. Operand checking and completion
each use their own evidence for these prefixes and for cleanup. Lowering
saves the reached step and exit in `LoopArrivals` before restoring the
enclosing targets. An authored cursor can still fail its initial test
when every visit returns. Only a surviving advance can reach a later test.

The seed collects local departures in the body even without an outer
collector. Join continuing paths before completing repeated registrations.
Keep a break's executed prefix through that operation, then join it at
the loop exit. The [loop controls](../workloads/level-2/booter-cli/conditional-loop/README.md)
exercise both destinations and their replacement by cleanup.

## Local transfers in callbacks and deferred blocks

The loop below belongs to the callback. Each `continue` advances the
loop. The supplier runs its finalizer once after the call, giving
**78 91**. Replacing `continue` with `break` exits the loop on the first
visit and gives the same trace.

```cod
default UInt64
using symbol "std:io" @print
proc invoke(here body() -> void) -> void { body() }
proc demo() -> void {
    try { invoke() { for (i in (0 .. 2)) { continue } } }
    finally { behave @print(78:UInt64) };
    behave @print(91:UInt64)
}
demo();
```

Replace the loop with `case true of { _ -> { fallthrough }; _ -> { behave @print(17:UInt64) } }`
for **17 78 91**. In the loop, wrapping just `continue` in
`try { continue } finally { behave @print(77:UInt64) }` gives
**77 77 78 91**. Wrapping the whole loop instead gives **77 78 91**.
Only the first placement crosses that finalizer on each transfer.

**Save the active finalizer with the local destination when lowering
the loop or case.** Reuse [checked transfers](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/semantics/CompletionChecking.cod#L1893-L1924)
and the existing [cleanup paths](#pending-actions-across-control-transfers)
in both `here` callbacks and deferred blocks.

1. In [lower_loop_body](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/object/ModuleLowering.cod#L5552-L5573) and
   [lower_case](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/object/ModuleLowering.cod#L5448-L5483), save and restore one finalizer
   boundary alongside the join and next-step labels. Use the same
   boundary to prepare a `break` value and to deliver `break`,
   `continue` or `fallthrough`.
2. If the active finalizer matches, take the checked exit, next step
   or arm scan, including cleanup of a double-braced arm. Otherwise use the
   marked local cleanup landing. After `finally`, [resume](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/object/ModuleLowering.cod#L6306-L6322)
   the transfer unless cleanup replaced it. Diagnose a missing required
   landing before emitting a jump.
3. Keep the lexical finalizer chain for checking. A supplier's finalizer
   can enclose the entire callback without running inside its generated
   function. Preserve [outward transfers](CallEntry.md#control-destinations-in-a-here-callback)
   and the [owning drain](#defer-destination-and-repetition). This adds
   no runtime state or second control-flow walk.

**A different finalizer can be active.** Replace the body of `demo`
with this delayed caller.

```cod
try {
    {{
        try { defer { for (i in (0 .. 2)) { continue }; behave @print(61:UInt64) } }
        finally { behave @print(76:UInt64) }
    }}
} finally { behave @print(78:UInt64) };
behave @print(91:UInt64)
```

Expect **76 61 78 91**. The registration's inner try has finished
when the full scope drains. The outer try is still active. Testing only
for the presence of a finalizer would route the local transfer through
the wrong cleanup. Apply CoD v0.8.2 [loop body scope](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#loop-body-scope)
and [deferred execution](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#deferred-registration-and-execution).

**Coverage.** At f98c058 the trusted seed gives **78 91** and
**76 61 78 91**. Both booters accept declarations and emit the C
provider. After
[callback entry resets the local labels](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/object/ModuleLowering.cod#L16807-L16820),
[local delivery](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/object/ModuleLowering.cod#L5486-L5544) compares the target's lexical
finalizer with the current lowering finalizer. For the callback, both
booters emit a jump to `no_node()` and fail backend construction. For
the deferred block they try to resume a spurious transfer after restoring
the outer targets and stop with `IndexOutOfBoundsError` during emission.

**Bootstrap implementation.** The booter now saves the active lowering
finalizer alongside the local case or loop labels. Value preparation
and both local delivery paths use that saved boundary. The
[callback and delayed controls](../workloads/level-2/booter-cli/conditional-loop/README.md)
include the two examples above, a crossed finalizer, case scanning,
feedback, a call break and a supplier return.

## Route the failure without losing the original

Prefer [compiler-local handler scopes and direct edges](#keeping-the-original-exception-live)
when the destination is known. Preserve exception identity, trace at
construction and readonly cause through propagation. Track a single custody
obligation independently of typed access. Use the declared throw contract
for static checking. A broad declaration cannot acquire the narrower
guarantees of one known initializer.

Consider catches in source order. For ordinary matching follow consecutive
standard rethrow wrappers to the underlying exception. A wrapper clause
can inspect the incoming tip. Stop at a business exception or aggregate.
Retain the tip and chain even when typed access selects the underlying
object. See [wrapper matching](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/ExceptionControl.md#wrapper-aware-catch-matching).

Retained causes need storage beyond the catch. The bounded
[shared runtime](../booter/shared/runtime/cod_lang_runtime.c) uses numeric
handles into execution-local history. This permits backing growth at the
cost of retaining records through execution. Keep the
[low-memory design](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/ExceptionControl.md#bounded-process-oom-information)
separate. Basic reporting must work without the failing allocator.
Reserve bounded process storage, keep the earliest record and rotate later
records. An evicted diagnostic must never resolve to another occurrence.
This design goal exceeds what the cause table alone provides.

## Keeping the original exception live

When a procedure catches an exception and constructs a wrapper, an outer
catch can outlive the first handler. A link into the first handler's
local storage would dangle. Keep three questions separate.

* **Where does propagation go?** For a known throw, compile the accepted
  types and destinations of enclosing handlers into control edges. Bring
  cleanup and restoration along each edge. Rethrowing the incoming tip
  preserves its identity even if the clause borrowed an underlying object.
  H-268 needs no runtime registration table to express that path.
* **Who releases the payload?** In the booter's
  [owning outcome](../booter/docs/ModuleGraph.md#lowering-an-owning-exception-through-cleanup),
  branch on completion before consuming a result. Transfer the owner,
  selection and failure information together. Vacate a source when taking
  custody. Nested saves need independent storage. Release an unpublished
  acquisition on every failure after acquisition, including a failure
  inside initialization. Do not release it again from the old holder.
* **Which object does an earlier loan select?** For `from original` in the
  same region, the new holder may keep the first object alive. A typed
  loan of that object would still select the original subtype's field,
  independently of the wrapper. A live lexical slot or a diagnostic index
  cannot prove this. Track [instance custody](../booter/docs/ModuleGraph.md#checking-direct-exception-custody-through-a-source-call)
  on each normal and failure edge. In the direct local case distinguish
  success, a caught failure before handoff and release of the final holder.
  Diagnose unsupported surviving loans where the compiler lacks proof.
  Revisit that path once both outcomes carry the original selection and
  the checker can follow the actual instance through a holder change.
  Joins, captures, calls, loops and delayed work need their own evidence.

## Cause history and reporting under allocation failure

In the [bootstrap runtime at 04c7a86](https://github.com/e-wrks/cod-seed/blob/04c7a869a1a572a20978f5f64d703dfe12e652f6/booter/shared/runtime/cod_lang_runtime.c#L1781-L1840),
an explicit chain appends the category, site, requested and available
sizes and prior cause. A one-based index survives reallocation. Zero
ends the chain. Walking it allocates nothing. The
[thread-local history](https://github.com/e-wrks/cod-seed/blob/04c7a869a1a572a20978f5f64d703dfe12e652f6/booter/shared/runtime/cod_lang_runtime.c#L49-L77)
starts empty and `cod_lang_exception_finish` frees it as a unit.
Discarded records therefore cost space until execution finishes.
Initial allocation or later growth can fail. Leave the earlier chain
intact and report a fresh unchained allocation failure. A later append
must still work. A site or cause index has no meaning in another image.

The process reserve planned under H-516 and H-517 has a different job.
Keep the first published allocation failure permanently and evict the
oldest later record on rollover. Serialize publication so concurrent
readers see complete observations and exactly one first record. Detect
stale references before displaying a reused slot. Report unavailable
details and mark truncated traces. Neither recording nor basic reporting
may recurse into the failing allocator. A diagnostic slot cannot be the
sole owner of a cause, a body failure or a deferred member. Overwriting
one changes no live exception. Check this distinction with an old exception
still held across more failures than the reserve can store.

## Implementation and limits

Compare [seed exceptions](../seed/lang_exceptions.hh) and
[exits](../seed/lang_seed_exits.hh) with the booter's
[exception payloads](../booter/cod/semantics/ExceptionPayload.cod),
[completion checks](../booter/cod/semantics/CompletionChecking.cod) and
[object layout](../booter/cod/object/ExceptionObjectLayout.cod).
[RestorePending](../workloads/level-2/argument-defaults/RestorePending.cod)
distinguishes a locally recovered replacement from cancellation. The
[observer](../workloads/level-2/argument-defaults/) expects `3 5 release 17`.

At [3860d6e](https://github.com/e-wrks/cod-seed/blob/3860d6eab9ebbe3239fb8dfa6030a4f3e19103da/booter/cod/object/ModuleLowering.cod#L1343-L1355),
a loop registering a deferred print of 7 twice before returning 42 gave
`7 7 42` through the seed. Both booters could emit files that failed to
link for lack of `cod_lang_exception_site`. Two successive copies of the
block worked. The same missing dependency affected a single-brace callback
with a deferred block. Adding an unrelated array read to that caller
hid the fault. Check the standalone link and execution with the minimal
caller when reviewing repeated registrations.

At [e0024f4](https://github.com/e-wrks/cod-seed/blob/e0024f418f555f2c80ed169476d76f177980ba23/booter/shared/native/llvm/cod_llvm_commands.c#L2061-L2077)
both booters still missed the site function for the [single-brace example](#defer-destination-and-repetition)
and the [free-only object](#linking-defer-records). Supplying only the
existing site function during diagnosis restored **73 95 95** and **73 71**.
The double-brace variant stopped earlier in [completion checking](https://github.com/e-wrks/cod-seed/blob/e0024f418f555f2c80ed169476d76f177980ba23/booter/cod/semantics/CompletionChecking.cod#L3099-L3119).
The seed gave both expected callback orders. The link and destination
corrections are pending separately.
