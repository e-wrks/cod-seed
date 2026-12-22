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
