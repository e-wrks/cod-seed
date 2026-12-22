# Result destinations and control flow

[Destinations](../workloads/level-2/callback-transfers/Destinations.cod)
passes a callback to `enter`, which adds one to its result. Inside
`() => { effect return leaf() }` the transfer returns from the supplier,
giving 41. Inside `() => {{ effect return leaf() }}` it returns from the
callback, so `enter` adds one and gives 42. Both calls reach the same leaf.

[CoD v0.7.1 callable results](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#establishing-a-callable-result) ·
[Receiving lists](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#receiving-destinations-and-overlap) ·
[Tail transfer](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#explicit-tail-transfer) ·
[Generator feedback](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Iteration.md#completion-and-feedback)

## Determine the contract before choosing storage

Use a declared or independently established contract. Otherwise infer from
independent normal completions and check all remaining paths against it.
A recursive use of an undetermined result supplies no evidence. A bottom
path has no normal successor. Require the unique least common admissible
result, preserving [numeric context](ScalarValues.md), access, owner and
public action roles. Diagnose disagreement at the producer even when no
caller observes it.

Distinguish an eligible function tail from a discarded expression in a
procedure. A full scope has its own result and cleanup. A grouping block
does not. Reject statically established missing results before publication.
A reachable completion that can only be decided at execution still needs
the `MissingReturnError` path. Keep cleanup capable of supplying or
replacing a result. An infinite loop alone gives no evidence of fallthrough.

Use a [caller-provided logical destination](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/ConstructionAndAcquisition.md#caller-provided-result-destinations)
(H-571) for every result kind. This leaves a scalar free to travel in a
register. In LLVM, separate [evaluated bits and typed places](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/SymbolicDynamicScope.md#evaluated-bits-and-storage-places)
(H-257). A read produces an SSA value that later writes cannot change.
Addressable targets still need their owner and selected location.
Keep the prepared result private until [cleanup](Cleanup.md)
settles the completion. Save bits at preparation. Save a borrow's selected
target and access then, and read through it at reception. Transfer custody
of an owning result once or discharge it on abandonment.

For receiving lists select existing destinations at the prescribed time,
evaluate the producer once and expose new bindings on success. Independent
values can swap. Cross-entry overlap between a write and a borrowed
payload read is undefined, even with a fresh value receiver (H-576).
Overlapping writes from different entries are also undefined, including
for independent value outputs (H-593). A general snapshot or a chosen
field order would invent an overlap guarantee. Multiple nonconflicting
reads may share a target. Binding distinct slots to the same target does
not itself access that target's payload.

## Control edges that survive a call

* For `effect return`, [send](CallEntry.md) under the current bindings.
  Retain a prepared call with no ready payload. Run cleanup, settle any
  replacement, retire the activation and enter the surviving call once.
  Use the original destination and the surviving handlers. Reject loans
  into retired storage. Bound control stack growth across transfers,
  adapters and failure propagation. A diagnostic is required where that
  guarantee is unsupported.
* Keep an ordinary returned call ordinary. An [implicit optimization](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/ConstFunctionsAndTailCalls.md#tco-and-the-callable-abi)
  would also need to prove that earlier cleanup preserves effects, failure,
  conversion and result inspection. Defer that proof until the optimization
  is justified.
* Prepare a synchronous generator once. Each yield hands its payload to
  the body under the header's binding or transfer mode. The reached tail
  or `continue` sends the required feedback to that handoff. `break`
  finishes the traversal. A supplier return unwinds through the producer.
  A failure escaping the supplied body reaches the supplying site even if
  the producer surrounds the handoff with a catch. Preserve cleanup and
  live owners across forwarding. In `yields ref T in here` (H-604), `here`
  names one generator activation throughout the traversal. A single-brace
  loop shares the enclosing full scope. A `while` repeats its test without
  a feedback payload.

## Implementation and limits

See the [seed exit path](../seed/lang_seed_exits.hh) and the booter's
[completion checks](../booter/cod/semantics/CompletionChecking.cod) and
[transfer lowering](../booter/docs/ModuleGraph.md#explicit-tail-transfer).
The [transfer](../workloads/level-2/tail-transfer/) and
[callback](../workloads/level-2/callback-transfers/) cases cover specific
booter paths. They establish neither general generator lowering nor seed
support for explicit transfer.

At [87c2788](https://github.com/e-wrks/cod-seed/blob/87c27880a491d2a23f4057ac5447e3d2c39c8269/booter/cod/semantics/CompletionChecking.cod#L3605-L3622)
both booters diagnosed empty and bare-value nonvoid procedures. Giving
[`price`](../workloads/level-2/tail-transfer/Missing.cod) the body
`if (true) { 0:UInt8 } else { return 42 }` still suppressed the diagnostic.
Both booters accepted it and printed `91 91`. The excluded return cannot
provide a result. With `flag` in place of `true`, the runtime check correctly
gives `91 42`.
