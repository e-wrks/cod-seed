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
(H-571) for each received result. This leaves a scalar free to travel in a
register. In LLVM, separate [evaluated bits and typed places](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/SymbolicDynamicScope.md#evaluated-bits-and-storage-places)
(H-257). A read produces an SSA value that later writes cannot change.
Addressable targets still need their owner and selected location.
Keep the prepared result private until [cleanup](Cleanup.md)
settles the completion. Save bits at preparation. Save a borrow's selection
and access then. Read through it only for a value receiver. Transfer custody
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

## Proving normal completion

In [Missing.cod](../workloads/level-2/tail-transfer/Missing.cod), `price`
is a procedure that owes its caller a `UInt8`. The caller tries true,
then false, printing 91 if it catches `MissingReturnError`. Replace only
the body of `price`.

| Body | Required outcome | Both booters at 6e99350 |
| --- | --- | --- |
| `if (false) { return 42:UInt8 }` | Diagnose at the declaration | 91 91 |
| `case flag of { _ -> { break 42:UInt8 } }` | Diagnose at the declaration | 91 91 |
| `try { 42:UInt8 } finally { {} }` | Diagnose at the declaration | 91 91 |
| `case flag of { _ -> { try { return 42 } finally { break } } }` | Diagnose at the declaration | 91 91 |
| `if (flag) { return 42:UInt8 }` | 42 91 | 42 91 |
| `case flag of { _ -> { try { break } finally { return 42 } } }` | 42 42 | 42 42 |

The value break supplies the case. The procedure discards that tail.
Change `proc price` to `func price` and the value break and protected
42 each give **42 42** under CoD v0.8.2 [callable results](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#establishing-a-callable-result).

**Keep three questions separate in the existing checks for `if`, `case`
and `try`.** Can execution reach the transfer? Which destination receives
the [outcome after cleanup](Cleanup.md#branch-transfers-through-cleanup)?
Does that arrival establish normal completion or deliver a result to
this invocation?

Use the existing [scope path alternatives](https://github.com/e-wrks/cod-seed/blob/6e99350885460024daf24aff3168d04bcc2551d5/booter/cod/semantics/CompletionChecking.cod#L3457-L3470)
for a proved normal path, no normal path and an unresolved path. Before
diagnosing a missing result, prove the procedure can reach its end
normally and account for surviving returns to it. Keep the runtime
check for genuinely conditional delivery. A dead or cancelled return
cannot excuse a missing result. At 6e99350 [scope checking](https://github.com/e-wrks/cod-seed/blob/6e99350885460024daf24aff3168d04bcc2551d5/booter/cod/semantics/CompletionChecking.cod#L3552-L3601)
leaves cases and protected expressions open, and [the diagnostic](https://github.com/e-wrks/cod-seed/blob/6e99350885460024daf24aff3168d04bcc2551d5/booter/cod/semantics/CompletionChecking.cod#L3631-L3649)
can be suppressed by a recorded return alone.

The booter now asks for the end of a required procedure explicitly in
[completion checking](../booter/cod/semantics/CompletionChecking.cod).
Work back from the ordinary end. A reachable return that may survive
cleanup keeps the question open, as does an unresolved path. Either
prevents a static refusal even beside a proved normal end. An escaping
failure contributes no normal end. The separate checks for feedback
and a caller's suffix still need only one proved normal route.

The literal test must itself complete. Both arms undergo operand
checking. When the selected arm departs, [lowering](../booter/cod/object/ModuleLowering.cod)
uses the same literal decision to avoid reviving execution through the
unused arm. The [replay](../workloads/level-2/tail-transfer/missing.py)
covers the six rows above, including both function controls. This
diagnostic leaves unproved paths such as loops and delayed blocks open.
It supplies no inference evidence for an omitted result.

## Inferring void from normal completion

In this function the `case` supplies an integer to `n`. The following
bare return supplies `void` to `choose`. Both calls must finish and
the caller must print **91**.

```cod
default UInt64
using symbol "std:io" @print
func choose(flag:bool) {
    val n <- case flag of {
        true -> { 17:UInt64 }
        false -> { 19:UInt64 }
    }
    return
}
proc demo() -> void { choose(false); choose(true); behave @print(91:UInt64) }
demo();
```

**Use the ordinary result checks and [normal completion proof](#proving-normal-completion)
for omitted results.** Under [CoD v0.8.2](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#establishing-a-callable-result),
establish the contract from independent evidence and check every
remaining delivery against it. Keep eligible value tails in the ordinary
type join even when the caller [discards the call](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#normal-tails-in-a-void-context).

* Track the path to the next item separately from a return to this
  invocation. Reuse the three path states for each question. Only a
  proved path supplies evidence. A normal prefix lets the next item
  contribute. A normal `void` tail, a bare return or a completed
  `return E` with `E` of type `void` can establish `void`. A branch
  whose arms both return has no normal successor but can still
  establish the enclosing function's result.
* Reuse the checked arm results and [destinations after cleanup](Cleanup.md#branch-transfers-through-cleanup).
  For `case`, include the reached end of the scan and surviving local
  breaks. For `try`, use the actual handler arrivals. A finalizer that
  returns can turn a pending throw into success. A finalizer that throws
  can cancel the only return. A full scope consumes its own return.
* Require the same [independent evidence](https://github.com/e-wrks/cod-lang/blob/v0.8.2/design/CallableResultInference.md#completion-without-a-value)
  for an ordinary procedure with no written result. Preserve the
  separate default for a standalone throw-only full scope. For a loop,
  a reachable false test or surviving break can reach the next item.
  A back edge only resumes iteration.

**Earlier limits.** Both [6e99350](https://github.com/e-wrks/cod-seed/tree/6e99350885460024daf24aff3168d04bcc2551d5)
booters and the b525492 first booter
reported operand code 4 at `choose`. Replacing the initializer by
`if (flag) { 17:UInt64 } else { 19:UInt64 }` works. Using
`try { 17:UInt64 } finally { {} }` fails. Writing `-> void` gives **91**
in all three. The same gap affects a body consisting only of
`case flag of { _ -> { break } }` or `try { {} } finally { {} }`.
An `if` with two empty arms works without the annotation.

Select `IndexOutOfBoundsError` from
`std:exceptions` and replace the body with
`throw IndexOutOfBoundsError(1:UInt64, 0:UInt64)`. The booters correctly
require a contract. Wrapping the throw in `while (true) { ... }` or
changing just `func` to `proc` incorrectly admitted the definition through aa2b642.
With `while (flag)`, the first false test supplies a normal exit.

The [omitted void replay](../workloads/level-2/tail-transfer/README.md#evidence-for-an-omitted-void-result)
also checks ordinary procedures. Their statement tails fix how a call
can be used, but the definition still owes evidence of a normal exit.
An omitted callable cannot supply its own prefix through recursion.
Keep the standalone full scope's separate default.

In the booter's [result path calculation](../booter/cod/semantics/OperandChecking.cod),
pass a reached local break through mandatory prefixes and selected
alternatives. Only its own loop consumes it. A false literal excludes
the body, and an unconditional back edge supplies no exit. Store positive
evidence of normal cleanup completion at the protected expression.

For a pending definition, use the completed [scope paths](../booter/cod/semantics/CompletionChecking.cod)
and [cleanup destinations](Cleanup.md#branch-transfers-through-cleanup).
An independent delivery suffices beside an unresolved alternative.
Reaching the loop body again gives no result. A finalizer can supply
its own return or resume a prior one. Resumption needs positive evidence
before a suspended return can count. Without that evidence leave the
result unproved. Keep the existing fixed child and defer check separate.

When the first calculation leaves cleanup open, ask the same scope
query whether control reaches the cleanup's own end. Cache that answer
even if it remains open. An inner catch can reach this end. A catch
outside the cleanup cannot. A replacement instead follows the enclosing
destination, so prepare its path separately for that route. A `continue`
can encounter such a replacement before it reaches the next test.

Check the operands of an output operation before using it as a normal
prefix. An ordinary procedure helper proved in the initial calculation
can supply a prefix in the pending check in either declaration order.

At 83ae858 an ordinary procedure using the opening example still lost the
return after a checked initializer. Follow the initializer with the
binding's successor as its normal destination. An early return or cleanup
replacement inside the initializer can also reach this invocation. With
a throw after the binding, only such a surviving return can establish
the result. For a checked `return E`, send normal completion of `E` to
the return destination. A return inside an ordinary child full scope
completes that child and then follows the child's consumer.

Keep a fixed deferred block's proof of resumption local to its checked
drain. A pending call in cleanup cannot by itself establish resumption.
See [pending call results](SemanticGraph.md#pending-call-results) for
prefixes that depend on another definition and the
[producer and use replay](../workloads/level-2/tail-transfer/README.md#pending-void-calls)
for the distinction between reached and replaced returns.

At b525492 the [result path calculation](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/OperandChecking.cod#L41942-L42147)
loses `case` and `try` paths and assumes a possible false test for
every `while`. The [procedure shortcut](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/OperandChecking.cod#L3942-L3959)
can supply `void` before checking the exits. Feed the same completed paths
to [result validation](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/OperandChecking.cod#L42264-L42300)
and carry [pending results](SemanticGraph.md#pending-call-results) to
their consumers. Reuse the existing control edges.

## Inferring scalar results from normal completion

In [Missing.cod](../workloads/level-2/tail-transfer/Missing.cod), replace
the whole declaration of `price` with `func price(flag:bool) { 42:UInt8 }`.
Keep the calls in true, false order. The function delivers `UInt8` twice.
The caller widens each value to print **42 42**. Ignoring both calls or
removing them altogether leaves the same result contract.

**Use the [same completion proof as for void](#inferring-void-from-normal-completion)
and the ordinary result checks.** Apply a written result or an independently
established compatible declaration first. Otherwise use the checked type
at each independent delivery to this invocation. An eligible function tail
and an explicit value return supply the same evidence. A procedure
discards its normal tail. Keep [pending dependencies](SemanticGraph.md#pending-call-results)
until the checked paths and operand types establish the contract.
[CoD v0.8.2 callable results](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#establishing-a-callable-result)

| Body of `func price(flag:bool)` | Evidence and expected prints |
| --- | --- |
| `if (flag) { return 42:UInt8 }; 43:UInt8` | Explicit return and tail agree on `UInt8`. **42 43** |
| `if (flag) { return 42:UInt8 }` | The return establishes `UInt8`. The other path still owes a value and raises `MissingReturnError`. **42 91** |
| `if (flag) { return 42:UInt8 }; 1:UInt8 + price(true)` | The first return establishes `UInt8` independently of the recursive call. **42 43** |
| `defer { if returning (val n) { return 9:UInt64 } }; 7:UInt32` | Prepare 7 as `UInt64`. The deferred return replaces it. **9 9** |

Join independent values at their checked destination using the
[unique least common admissible result](https://github.com/e-wrks/cod-lang/blob/v0.8.2/design/CallableResultInference.md#unique-least-common-results).
If no unique result exists, require an explicit contract and valid
conversions. For example, `Int64` and `UInt64` have no lossless numeric join.
Check every delivery against it, including recursive uses and results
prepared before cleanup. The `if returning` pattern consumes the completed
contract. In the last row, reject `n:UInt32` at the pattern. A return of
`n` alone cannot establish its type.

Use the same [scalar result check](#joining-scalar-branch-results) for
separate returns, full scopes and value-producing branches.

**Bootstrap coverage.** The [paired examples](../workloads/level-2/tail-transfer/README.md#inferring-scalar-results)
exercise ordinary named functions and explicit procedure returns.
The [booter](../booter/cod/semantics/OperandChecking.cod) accumulates
typed deliveries on the definition. It checks independent scalar arms
and validates the surviving route separately. A literal-excluded return
or one after a proved noncontinuing prefix still needs a compatible
operand. It cannot widen a different return. A prepared result that
cleanup can inspect participates in the join before replacement.

For a fixed delayed block, seal a bound return pattern only after
checking the independent deliveries. A read of the binder waits for
that pattern. Keep the callable's initialized locals on the scope and
the waiting tests on the signature. Preserve the ordinary proof of
normal delivery through cleanup.

The [seed](../seed/lang_seed_bodies.hh) reuses the scalar join for
ordinary results and full scopes. It can prepare recursive arithmetic
from an earlier typed return when the final type agrees, including
nominal identity. A change to that prepared type hits a translation
limit. Partial returns and the existing procedure statement-tail
limit remain separate. The booter owns the diagnostics.

**Observed limits at b525492.** Both booters reject the opening call at
5:25 with code 4. With no calls the [final check](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/OperandChecking.cod#L42279-L42300)
rejects the scalar tail at 3:6 with code 17. Writing `return 42:UInt8`
hits the [explicit return check](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/OperandChecking.cod#L22338-L22348)
at 3:32 with code 10. All 54 omitted variants stopped and their written
controls passed. The trusted seed stopped on the 48 called variants and
translated 47 written controls. The partial return remains outside its
profile. Reuse the scalar join in its [full-scope completion](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/seed/lang_seed_bodies.hh#L17258-L17323)
for ordinary results while preserving each invocation's exit rules.

## Joining scalar branch results

In [the price example](ScalarValues.md#declared-result-context-in-branches)
give the arms the typed values `16777217:UInt32` and `19.0:Float32`.
Both can supply the declared `Float64` result. Expect **16777217 19**.
With no established result, the same pair has `Float64` as its unique
least common type in either order.

**Use the ordinary [result checks](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#establishing-a-callable-result)
at each [normal delivery](#proving-normal-completion) of an `if`, `case`
or `try`.** With a known destination, check each contributing value
against it as for an explicit return. Otherwise use [scalar inference](#inferring-scalar-results-from-normal-completion)
and check the remaining deliveries once the contract is established.
[Discarded normal tails](#discard-through-nested-branches) need no common
payload type.

* Keep the complete checked type, including nominal identity, backing
  and unit. Apply [whole-type lossless widening](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Storage.md#numeric-conversions)
  only to compatible values. A `UInt32` operand cannot implicitly supply
  `Float32` even when its current value is 17. Keep [borrowed targets](#borrowed-branch-results)
  under their own owner, access and layout checks.
* Evaluate the selected arm once. Use its checked source and destination
  types to convert the value before saving it for cleanup or passing it
  to the join. Reuse the booter's [operand conversion](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/object/ModuleLowering.cod#L4542-L4556)
  in [arm preparation](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/object/ModuleLowering.cod#L4796-L4837)
  and the seed's [result conversion](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/seed/lang_llvm.hh#L2358-L2366)
  in [value delivery](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/seed/lang_llvm.hh#L6860-L6864).
  A normal finalizer resumes the prepared outcome. A replacement
  follows its own checked destination.

With `type Line =: UInt32`, `try { 1:Line } finally { {} }` delivers a
`Line`. A body and catch both delivering `Line` retain the same identity.
An independently declared `type Column =: UInt32` cannot supply `Line`
implicitly. A bare numeral also needs the [explicit brand](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Storage.md#numeric-brands).

**Observed at b525492.** With `-> Float64`,
`if (flag) { return 16777217:UInt32 }; 19.0:Float32` prints **16777217 19**
on all three drivers. The same values in a single `if`, `case` or `try`
with a catch fail even with that declaration. The booter's [scope and arm checks](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/OperandChecking.cod#L20321-L20351)
handle unsigned widening and exact arm matches respectively. Its existing
[numeric join](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/OperandChecking.cod#L37701-L37719)
and the seed's [common value type](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/seed/lang_scalar_operations.hh#L20-L37)
already cover this pair. Both booters also reject the single `Line` in
`try` above. The [plain merge](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/OperandChecking.cod#L20305-L20319)
loses the brand where [the scalar result copy](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/OperandChecking.cod#L20204-L20218)
preserves identity and backing. The seed delivers `Line`.

**Saving an independent result.** Consider a local `x` holding 17 in
`if (flag) { try { x } finally { (x <- 7:UInt32):void } } else { 19:UInt32 }`.
A value receiver needs **17 19**. Reading the selected place after
cleanup gives **7 19**. This holds for an unannotated `val` too, so
[the literal context](ScalarValues.md#declared-result-context-in-branches)
alone cannot establish when to read.

[Operand checking](../booter/cod/semantics/OperandChecking.cod) keeps
independent receipt and the mode for retaining an arm's place in separate
bits of the same byte. The value request reaches body and handler tails
through nested guards. It survives clearing the place mode at a protected
expression. A retained selection or a provisional argument still follows
its own route. [Lowering](../booter/cod/object/ModuleLowering.cod) converts
independent values at arm preparation. [Seed emission](../seed/lang_llvm.hh)
uses the checked join type when it saves a value or delivers a PHI input.
[The replay](../workloads/level-2/tail-transfer/branches.py) checks snapshots,
replacement returns and equal and distinct brands. Callable result inference
and proof of required delivery are separate checks.

## Discard and reception

This procedure must print **91**. The standalone `p;` supplies no value
to a consumer. Replacing it with `p:void` or `for (i in 0 .. 1) { p }`
must leave the result unchanged.

```cod
default UInt64
using symbol "std:io" @print
region Store {}
proc demo() -> void {
    own region r:Store <- make region(32 -> ptr_bits) {}
    ptr p:UInt64 in r = null;
    p;
    behave @print(91:UInt64)
}
demo();
```

**Adopted for the seed and booter.** Represent the consumer's request
as one of two alternatives in the existing result reception path.
Match that request before resolving a target or loading its contents.

| Result use | What the consumer can request |
| --- | --- |
| `Discard` | No destination or projection. Discard adds no target address lookup, presence check or payload read. |
| `Receive` | The existing projection for that use. A value receiver can request a read. A receiver of a managed borrow takes the [complete selection](OwnerRelativeReferences.md#layout-belongs-to-the-selected-target), including permitted absence. |

Only the `Receive` alternative can enter the result delivery helper.
Require its value projection for a result read. Remove interfaces that
allow a discard flag alongside a projection or a bare result slot.
In the seed replace the independent discard flag on [expression emission](../seed/lang_llvm.hh)
with this choice. In the booter use a sum type in [lowering](../booter/cod/object/ModuleLowering.cod).
Derive it from the [checked result use](../booter/cod/semantics/OperandChecking.cod)
and the actual statement or tail receiver. Preserve the existing checks
for each discard context. This needs no extra pass or runtime tag.

Apply the same rule to [implicit and explicit discard](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/ResultsAndCleanup.md#normal-tails-in-a-void-context),
[loop bodies without feedback](https://github.com/e-wrks/cod-lang/blob/v0.8.0/design/RangedForAndGenerators.md#loop-bodies-with-no-result-receiver)
and [omitted components](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/ResultsAndCleanup.md#receiving-destinations-and-overlap).
Propagate the use only along normal result paths, including grouping
tails and continuing arms. Check explicit transfers at their own
destinations. A call retains its contract. A [directly discarded full
scope](SemanticGraph.md#preparing-branch-results) has its own void
destination. Preserve required storage, effects, departures and
[cleanup](Cleanup.md). Release a dropped owning result exactly once
before draining the enclosing invocation's deferred actions.

**Counterexample at [0fce719](https://github.com/e-wrks/cod-seed/commit/0fce7196e962dba6cd028c9f9ae96ae70a1b3fcb).**
The first booter printed 91. The [seed sequence](https://github.com/e-wrks/cod-seed/blob/0fce7196e962dba6cd028c9f9ae96ae70a1b3fcb/seed/lang_llvm.hh#L4157-L4163)
requested a value and discard together. The [name read](https://github.com/e-wrks/cod-seed/blob/0fce7196e962dba6cd028c9f9ae96ae70a1b3fcb/seed/lang_llvm.hh#L7699-L7702)
made the linked program raise `NullPointerException`. Explicit discard
printed 91 but still tried to resolve the absent position. Keep `(p:UInt64):void`
distinct. The inner conversion requires a read and retains its ordinary
[checked exception](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/BuiltinModules.md#standard-exceptions-and-output).
See [required accesses when discarding](OwnerRelativeReferences.md#required-accesses-when-discarding).

**Bootstrap coverage.** The seed's expression emitter takes `Discard`
or `Receive` with the requested projection. Only a receiving use can
choose the source of a projected value. Sequences discard intermediate
expressions and pass the request to the final expression. The reached
`if`, `case` or protected tail inherits that use. A loop receives no
body result. The [installation scope](CallEntry.md#installation-scope)
governs restoration. A discarded name finishes any required
custody operation before stopping at the binding. This covers
[nullable names](../workloads/level-2/array-element-loan/README.md#discarding-a-nullable-name)
in the seed. The checked compilers already omit the intermediate
pointer read. Their more general result-use migration and remaining
address lookups in producer-specific paths are open.

## Discard through nested branches

In [`check_formals`](https://github.com/e-wrks/cod-seed/blob/7392065b4b53008419cddb5f800bf9edddb04aa4/booter/cod/semantics/OperandChecking.cod#L3243-L3247),
the loop records the first formal that needs later placement checks.
The next statement still has to run whether or not this formal qualifies.

```cod
if (facts[formal].row_access == (ForwardedRowAccess:RowAccess)) {
    placed_sum <- true
    if (dependent == no_node()) { dependent <- formal }
}
```

The [bits transfer](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Transfer.md#selecting-the-operation)
writes once and yields a readonly view of the destination. The empty
alternative leaves the destination alone. Both paths can continue.
Neither owes the next statement a payload.

**Adopted for the booter and seed.** Apply [discard or reception](#discard-and-reception)
at operand checking as well as emission. Under CoD v0.8.3
[normal tails in a void context](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/ResultsAndCleanup.md#normal-tails-in-a-void-context),
follow the same [result use](SemanticGraph.md#preparing-branch-results)
through each group tail, both arms of an `if`, continuing `case` arms
and the protected body and handlers of a `try`, at any nesting depth.

* Use the [normal completion proof](#proving-normal-completion) in both
  modes. Follow guards, resumed scans and [cleanup](Cleanup.md#branch-transfers-through-cleanup)
  to their actual destinations. A normal `finally` resumes the pending
  outcome. A departure can replace it. Discard cannot turn a throw,
  an outward return or an unresolved path into a proved normal exit.
* Under `Discard`, check each operation independently. Evaluate only the
  reached work, once. A normal arrival supplies no payload. Only
  `Receive` needs a common result or compatibility with its destination.
  Keep the ordinary [scalar](#joining-scalar-branch-results) and
  [borrowed](#borrowed-branch-results) checks for those deliveries.

For example, a discarded `case` may write 41 on one arm and do nothing
on the other. The same choice cannot initialize a `UInt64`. In a `try`,
start at 11 and either write 41 or throw before the write. Print 81 in
the handler, 78 in `finally` and the destination after the `try`. Success
followed by failure with a fresh destination gives **78 41 81 78 11**.

**Bootstrap gap.** With [8bbdd61](https://github.com/e-wrks/cod-seed/blob/8bbdd613fc7ec275ca47c9dd02b8d4795821db6b/booter/cod/semantics/OperandChecking.cod#L3243-L3247),
restoring just the implicit discard above makes the first booter reject
the inner `if` at 3245:13 with operand code 4. A reduced loop succeeds
when the outer guard is last and fails again with just `{}` after it.
The seed accepts both loop forms but also loses discard in a nested
statement outside a loop. Keep the explicit `(dependent <- formal):void`
until the original form passes selfcheck. Verify that later iterations
preserve the first selection and that the following statement still runs.

## Delivering a fresh view result

In the [cursor caller](ModuleWorlds.md#resolving-a-view-annotation),
`return { n -> offset, 7:UInt8 -> marker }` initializes two slots.
`return cursor(n)` forwards a fresh result with those slots already
prepared. Use the same [CoD v0.8.3 lexical record result](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/ResultsAndCleanup.md#lexical-record-results)
contract and existing result destination for both. Apply this decision
to trusted translation in the seed and to checking and emission in
the booter and planned production compiler.

* Bind each label once through the [checked component lookup](ModuleWorlds.md#selecting-a-view-component).
  Require every component exactly once. Diagnose an unknown or duplicate
  label at its use and a missing component at the result. Prepare operands
  once in written order. Save initialized bits for `val`. For `ref` and
  `ptr`, retain the [selection and actual owner](OwnerRelativeReferences.md#owners-of-view-components),
  including layout, presence and access. A later operand or cleanup can
  rebind the source or move its backing.
* Forward only a fresh compatible result. Reject an implicit copy
  from an existing view binding. Check each promised
  role against the actual supplying owner and require the target to
  survive the wrapper's cleanup and subsequent use. A bare `Cursor` has
  zero roles. The [forwarding check at 1607ce4](https://github.com/e-wrks/cod-seed/blob/1607ce4621d2a6deab016741716169347a47c99d/booter/cod/semantics/OperandChecking.cod#L22447-L22480)
  required type applications even for this case. For a cursor borrowing
  text in L, receiving it as `Cursor[R]` still requires proof that R
  denotes the same actual owner.
* Carry the checked slot offset on each labelled operand and the record
  extent on the result through interface publication and calls. Give
  lowering those facts directly. The [return path at 1607ce4](https://github.com/e-wrks/cod-seed/blob/1607ce4621d2a6deab016741716169347a47c99d/booter/cod/object/ModuleLowering.cod#L13018-L13070)
  indexed the current syntax tree's declarations for both. Reuse the
  existing operand facts and calling convention. Publish the new binding
  only after successful delivery.

**Cleanup control.** Give both components type `UInt64`, with `marker`
declared first. In a procedure return `mark(41:UInt64) -> offset` then
`mark(7:UInt64) -> marker` in the same labelled result. Each call prints
and returns its argument. Print 73 in `finally`, then read marker and
offset at the caller. Expect **41 7 73 7 41**. If the finalizer throws
and the caller's handler prints 81, expect **41 7 73 81**. If it replaces
the return using the same calls with 59 and 8, expect **41 7 73 59 8 8 59**.
A failed operand skips the remaining operands. A cancelled delivery
exposes no partial record.

## Returning a managed reference

The program must print **73 78 59 59**. The selected cell initially
holds 41. Cleanup grows the backing and writes 59 to that same cell.
The returned pointer and the original reference must both observe 59.
See CoD v0.8.0 [callable results](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/ResultsAndCleanup.md#establishing-a-callable-result)
and [scalar reception](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/ResultsAndCleanup.md#scalar-result-reception).

```cod
default UInt64
using symbol "std:io" @print
region Store {}
array Growth[UInt64]:UInt8
proc advance(a:UInt64 in O) -> void forall[owner O] {
    const ref more = make Growth(1048576, 7:UInt8) in O
    assert more[1048575] == 7:UInt8
    a <- 59:UInt64
    behave @print(78:UInt64)
}
proc moving(a:UInt64 in O) -> ptr UInt64 in O forall[owner O] {
    behave @print(73:UInt64)
    return case true of {
        true -> { try { a } finally { advance(a) } }
        false -> { a }
    }
}
proc demo() -> void {
    own region r:Store <- make region(32 -> ptr_bits) {}
    const ref x = make UInt64 in r { 41:UInt64 }
    ptr kept:UInt64 in r = moving(x)
    case kept of {
        null -> { behave @print(91:UInt64) }
        ref seen:UInt64 in r -> { behave @print(seen:UInt64) }
    }
    behave @print(x:UInt64)
}
demo();
```

**Adopted for the seed and booter.** A borrowed return requests the same
[selection as reference initialization](#reference-initialization-and-rebinding)
at the root of its operand. Propagate that request through each
[continuing branch](#borrowed-branch-results) and protected tail. Save
the reached locator once before leaving the protected body. Carry it
through cleanup and pending return, dropping it if another completion
replaces this one. A write through another binding remains visible.
Rebinding the source slot cannot change the saved selection.

Use the same [typed offset sources](OwnerRelativeReferences.md#sources-of-managed-offsets)
for a borrowed argument, a wrapper returning a call and each borrowed
[result component](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/ResultsAndCleanup.md#structural-results-and-receiving-lists).
On normal delivery, [the caller's use](#discard-and-reception) determines
whether to forward the locator, read through it or discard it. Only
the read resolves the target. An independent value return still saves
its bits before cleanup.

**Observed at [0fce719](https://github.com/e-wrks/cod-seed/commit/0fce7196e962dba6cd028c9f9ae96ae70a1b3fcb).**
With the [movement observer](../workloads/level-3/fixity-expressions/observe_move.c)
the seed and both booters produced **73 78 91 59** at both region widths.
The [booter](https://github.com/e-wrks/cod-seed/blob/0fce7196e962dba6cd028c9f9ae96ae70a1b3fcb/booter/cod/object/ModuleLowering.cod#L12846-L12858)
and [seed](https://github.com/e-wrks/cod-seed/blob/0fce7196e962dba6cd028c9f9ae96ae70a1b3fcb/seed/lang_llvm.hh#L8066-L8085)
subtracted the new base from an address resolved before the move. Binding
the same case to `const ref k` and then returning `k` worked. So did
`try { return a } finally { advance(a) }`. Reuse the existing selection
path directly without introducing a temporary binding.

[BorrowedReturn](../workloads/level-2/array-element-loan/BorrowedReturn.cod)
exercises this boundary for an incoming UInt64 word. In the booter, a
declared borrowed result requests selection at the written return. For
an argument the reverse result-use traversal records its written site
along continuing tails. Only the completed formal mapping and owner
agreement can turn that link into a word loan. This lets an independent
argument request bits even when a loan of the same expression would
preserve the selection. A placed word call already returns the position.
The checked arm plan and receiving slot consume it without another
conversion. Incoming slots still use their entry's backing for reads.

In the seed, the incoming lexical role contributes the same dependency
for a selected word as for a named loan. Reuse the initializer's managed
scalar selection through the protected arm and pass the result position
to the pending return or prepared argument. A departing arm contributes
no position. A reached null is a result under the declared owner.

## Borrowed branch results

In the [saved field caller](../workloads/level-2/array-element-loan/expressions.py),
`chosen` and `spare` refer to the items in rows 1 and 2. With a C
`UInt8` field, receive the selection through two branches.

```cod
const ref alias = case flag of {
    true -> { if (flag) { chosen } else { spare } }
    false -> { return }
}
```

With `flag` true, rebinding both names and growing the shared backing
must leave `alias` on row 1. It sees the later write of 59. Writing
23 through it must change just that byte. Expect **59 7 23 19 7 41**.
The same reasoning applies with either `if` or `case` at either level.
See CoD v0.7.3 [result joins](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/ResultsAndCleanup.md#establishing-a-callable-result)
and [case heads and control](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Source.md#case-heads-and-control).

**Adopted for the seed and booter.** Once the result contract requires
a managed borrow, the compiler interface for delivering each continuing
result must accept and return a [complete selection](OwnerRelativeReferences.md#layout-belongs-to-the-selected-target).
A present target requires its actual owner binding, relative byte offset
source and physical layout together. A nullable result represents absence
explicitly under its owner and layout contract. Use the same type at
the innermost producer, each intermediate join and final receipt.
Where a consumer handles several result kinds, use distinct alternatives
for independent bits and managed references. Only the reference alternative
can feed a managed borrow. Never accept a bare slot number or a raw address
there. Departures follow their own control edges.
A missing proof must give a located diagnostic. Never infer an address,
word layout or independent result from the absence of a planned position.

* Pass the required result use down ordinary block tails, branch arms
  and value breaks to their matching destination. Subjects, guards and
  preceding statements keep their own uses. Respect value reception,
  including parentheses that request a copy, and each full scope's own
  result contract.
* Check the owner, layout, access and lifetime of each contributing
  selection at every boundary it crosses, even with one continuing arm.
  A return from the enclosing procedure supplies no position to this
  join. Resuming the arm scan supplies none either. A binding introduced
  by an outer value pattern can outlive an inner arm yet end with the
  outer arm. Reject a loan of that local beyond the outer arm.
* Evaluate only the reached producer, once. Keep its selection through
  [cleanup](Cleanup.md), discard it if cleanup replaces the completion,
  and resolve it against the current backing only at access.

Reuse the existing [branch planning and delivery](OwnerRelativeReferences.md#nested-branch-results).
The selected offset can vary at runtime while the owner and layout are
already proved. This rule requires no new runtime representation.

### Reference initialization and rebinding

**Adopted for both compilers.** In the saved field caller, compare these
two ways to bind `alias` to an existing target.

```cod
ref alias = if (flag) { chosen } else { spare }
```

```cod
ref alias = rows[0].item
alias = if (flag) { chosen } else { spare }
```

Both request the same [managed selection](OwnerRelativeReferences.md#receiving-a-branch-into-a-reference)
from the branch. The second request comes from the existing slot even
when the assignment's own result is discarded. Apply this rule through
`case`, `if` and their nested producers.

For a [managed `ptr`](OwnerRelativeReferences.md#pointer-initialization-and-rebinding),
both operations receive a selection with a required owner and layout.
Check a named source's type, owner, access, lifetime and layout even when
it supplies absence. Clearing a pointer never reads the old target.
An assignment result keeps the selection just installed, including
absence, independently of later changes to either slot.

* Under CoD v0.8.0 [scalar result reception](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/ResultsAndCleanup.md#scalar-result-reception),
  a fresh `ref` can also materialize independent bits in its lexical
  owner. Those bits cannot supply a rebind.
* For [reference assignment](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Storage.md#reference-assignment-and-swap),
  identify the [live slot](CallEntry.md#stored-selections-and-live-slots) once.
  Check [rebinding permission](OwnerRelativeReferences.md#rebinding-permission-belongs-to-the-slot)
  on the destination. Check the selection against the slot's fixed target
  owner, type, access, lifetime and layout. Install the position once, after
  the right operand completes normally through cleanup. If control leaves
  the assignment, skip that store and preserve effects already performed.
* A consumer of the assignment's reference result receives the same
  selection with the destination's target access. Discarding the result
  requires no target read.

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

See [normal completion](#proving-normal-completion) for the branch cases.
At [87c2788](https://github.com/e-wrks/cod-seed/blob/87c27880a491d2a23f4057ac5447e3d2c39c8269/booter/cod/semantics/CompletionChecking.cod#L3605-L3622)
both booters diagnosed empty and bare-value nonvoid procedures. Giving
[`price`](../workloads/level-2/tail-transfer/Missing.cod) the body
`if (true) { 0:UInt8 } else { return 42 }` still suppressed the diagnostic.
Both booters accepted it and printed `91 91`. The excluded return cannot
provide a result. With `flag` in place of `true`, the runtime check correctly
gives `91 42`.
