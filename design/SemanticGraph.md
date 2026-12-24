# One meaning across compiler operations

In the [predicate helper](../workloads/level-3/fixity-expressions/PredicatePair.cod),
two function parameters have the same type. On `a9`, testing the first byte
with `lowercase` and the next with `identifier_byte` succeeds. Swapping them
fails. A declaration check can finish without generating an object. An
execution path that recovered the function from the parameter type alone
could pass that check and call the wrong predicate.

[CoD v0.7.1 callable selection](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#callable-selection-and-storage) ·
[Visibility and family identity](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Modules.md#visibility-and-family-identity)

## What a command may change

Use the same semantic graph for a given source revision, module interpretation
and target. Each invocation can build its own instance. A command requests
work, adds evidence and can prevent delivery. It cannot reinterpret an
established use. This matters when a provider needs only a signature and an
executable needs the body too.

| Producer | Evidence for the next consumer | Mistake to avoid |
| --- | --- | --- |
| Source and module visit | Retained spelling, site, syntax role, [definition and selected view](ModuleWorlds.md) | Leaving a borrowed token in a completed visit |
| Module world formation | [Selected declarations](ModuleWorlds.md#inputs-to-semantic-checks), interpretations and effective permissions, including all visible signatures with their modes, owners and constraints | Dropping a candidate because its body has no lowering yet |
| Call checking | [Selected identity and substitutions](Selection.md), [sending and receiving](CallEntry.md), dependencies on outstanding proofs | Choosing a fallback because an inferred result is pending |
| Body and flow checks | Required result, effect, lifetime and cleanup evidence at the use | Treating an in-progress recursive visit as proof |
| [Execution preparation](ExecutionPreparation.md#lowering-checked-operations) | The checked operation, representation, control edges and selected entry or dispatch alternatives | Repeating resolution from source or choosing a capture rule from the declaration route |
| Emission | Prepared operations with typed entry references, source sites and ABI names as needed | Inferring the meaning of an entry from its number or requiring an LLVM session for a source check |

Keep provenance with the records used to form worlds and report
diagnostics. At the use, supply an opaque identity for equality and
the facts the judgment needs from its selected view. For example,
give pattern lookup and coverage the same enum domain. Passing either
checker a choice of syntax or published rows still exposes origin,
even if a helper makes the choice. Keep that choice inside world
formation, including when completing a deferred binding. The emitter
uses that same domain to test a dynamic enum assertion. Compare the
operand with the canonical codes using the checked backing and input
representation. Retain the assertion site for failure.

A signature, schema or body proof can be pending for any declaration.
Record that dependency explicitly and complete it through the same view.
Never infer availability from the route to a binding, the command
being run or the existence of generated code.

Represent alternatives with distinct payloads as alternatives in the
implementation types. For example a written default request has a site and
no operand. An omitted parameter has neither. An operand index by itself
cannot represent both cases. Keep graph-owned data alive through its last
reader. Give a visit its own navigation state so a nested visit cannot
overwrite the parent's current declaration.

## Preparing branch results

In [`check_formals`](Results.md#discard-through-nested-branches), adding
a statement after the outer `if` must leave the inner transfer valid.
At 8bbdd61 the booter's [statement guard](https://github.com/e-wrks/cod-seed/blob/8bbdd613fc7ec275ca47c9dd02b8d4795821db6b/booter/cod/semantics/OperandChecking.cod#L42372-L42384)
passes a discard mode that the [inner join](https://github.com/e-wrks/cod-seed/blob/8bbdd613fc7ec275ca47c9dd02b8d4795821db6b/booter/cod/semantics/OperandChecking.cod#L20587-L20600)
ignores. The [case merge](https://github.com/e-wrks/cod-seed/blob/8bbdd613fc7ec275ca47c9dd02b8d4795821db6b/booter/cod/semantics/OperandChecking.cod#L21644-L21654)
disables discard and the [protected result check](https://github.com/e-wrks/cod-seed/blob/8bbdd613fc7ec275ca47c9dd02b8d4795821db6b/booter/cod/semantics/OperandChecking.cod#L21940-L21945)
uses a separate condition. The seed combines guard and result requests
only at the parent join in [ordinary](https://github.com/e-wrks/cod-seed/blob/8bbdd613fc7ec275ca47c9dd02b8d4795821db6b/seed/lang_seed_bodies.hh#L13219-L13235)
and [suspended](https://github.com/e-wrks/cod-seed/blob/8bbdd613fc7ec275ca47c9dd02b8d4795821db6b/seed/lang_seed_bodies.hh#L15271-L15279)
conditionals. Both can demand a common type too early.

**Decide the use before checking the arms.** Reuse the booter's reverse
result preparation and the seed's existing arm binding. Pass the same
[`Discard` or `Receive`](Results.md#discard-and-reception) request along
normal result edges. In the existing postorder checks combine control
outcomes in either mode. Only `Receive` can request a payload join or
a result slot. Lowering consumes that decision.
This needs no second walk or special rule for assignments.

* Establish discard for unused statements, ordinary procedure tails,
  established `void` function and `here` tails, loop bodies and empty
  alternatives without a result receiver, and the immediate operand of
  `:void`. A directly discarded `{{ ... }}` establishes its own void
  destination. Discarding a call leaves the selected callback contract
  and any [pending callee result](#pending-call-results) intact. Discard
  supplies no conversion, overload preference or missing type argument.
* Check conditions, subjects, arguments, initializers and both operands
  of a transfer under their own contracts. Keep inference and feedback
  independent of discard at a caller. Check a value break at its case
  destination and `return E` at its actual invocation. A void return
  accepts `return (dependent <- formal):void` and rejects the same
  return without `:void`.

## Pending call results

Given `func leaf() { {} }`, the body of `func relay() { leaf(); return }`
can reach its bare return. Both functions must infer `void`. Changing the
body of `relay` to `return leaf()` uses that same established result.
`func relay() { return relay() }` has no independent evidence. Require
a result contract for that cycle.

**Distinguish a pending result from an established contract in the
compiler types.** A pending use identifies its selected producer and
the check waiting on it. Only the established alternative supplies a
result contract, including `void`. A proved `void` contract says what
a successful invocation delivers. [Control flow](Results.md#inferring-void-from-normal-completion)
determines whether that success reaches the consumer.

Preserve the selected method, substitutions and prepared inputs.
When the result or cleanup evidence arrives, complete only the
dependent checks. Extend the existing [pending check](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/graph/ModuleGraph.cod#L2412-L2428)
with the outstanding dependency. An unproved contract blocks publication.
Apply the ordinary requirements of each use, including a branch tail,
explicit return, discard or deferred call. A recursive use can consume
a contract established on another path. The receiver's expectation
cannot determine the producer's result. Keep the selected producer fixed.
[CoD v0.8.2 callable results](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#establishing-a-callable-result)

For `tag(price(flag))`, let the `UInt8` overload of `tag` return 1 and
the `UInt64` overload return 2. With [the inferred price](Results.md#inferring-scalar-results-from-normal-completion),
expect **1 1**. Change only `42:UInt8` to `42:UInt64` and expect **2 2**.
Both prices print as 42. Keep the argument check for `tag` pending until
`price` supplies its actual type. Publish that same checked result to
every use, including a discarded call. Resume ordinary selection of `tag`
with the completed argument. This uses the same dependency as a pending
`void` call and requires no second walk of the producer.

At b525492 the booter's [early call check](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/booter/cod/semantics/OperandChecking.cod#L13585-L13586)
refuses the returned call. The intermediate call passes that check
but its pending result blocks the proof at `relay`. With `-> void` on
`leaf`, both calls to `relay()` reach the following print of **91**.
The trusted seed also [limits these uses](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/seed/lang_seed_bodies.hh#L5919-L5946).
Reuse its [completed results](https://github.com/e-wrks/cod-seed/blob/b52549270ee4d46f0ca3d7b182c472b5ee80a492/seed/lang_seed_bodies.hh#L17286-L17324)
for translation. The booter owns the proof and diagnostics.

**Bootstrap coverage for void.** In the [booter](../booter/cod/semantics/OperandChecking.cod)
keep the call's selected definition and actuals while a no-value use
waits. The enclosing use checks which result could fit. Proof comes
from the definition. Publish the checked result to those uses after
either the first result calculation or the late completion check.
A scalar producer still requires its own type, including when the
caller discards the result.

The [late check](../booter/cod/semantics/CompletionChecking.cod) can
depend on one distinct pending definition. Record its index on the
existing obligation. A reached call with proved preparation and a proved
continuation can wait for that definition. A second call to the same
definition shares the proof and still executes independently. Preserve
the wait through prepared handler and replacement paths under this
query. A cleanup's own resumption proof stays separate.

At a choice, an independent delivery settles the definition even if
another arm refers back to its caller. Follow the remaining links once
the definitions have been checked. A cycle without an independent
delivery still needs a contract. Multiple distinct pending definitions
in one body can leave a valid result unproved in this profile. The
index is built before deciding reachability, so even a helper under
`if (false)` can count as a second definition. A pending call in a
finalizer also cannot supply the proof that it resumes a prior return.

The [trusted seed](../seed/lang_seed_bodies.hh) keeps the selected
operation with its prepared inputs. A dependent expression in the
supported void subset carries an outstanding compatibility check until
completed results are available. Use the existing call completion
guards to require a reached normal delivery when the enclosing result
also depends on it. Keep the existing delayed input handling for a
prepared call. The [replay](../workloads/level-2/tail-transfer/README.md#pending-void-calls)
checks both declaration orders and argument effects.

**Bootstrap coverage for scalar results.** While preparing result uses,
record the operand ranges for eligible omitted definitions, including
uncalled definitions. Follow a single uniquely bound dependency first.
For `price() { tag(leaf()) }`, the range link schedules `leaf`.
Ordinary operand checking selects `tag` using the completed argument.
Each scheduled range is skipped in the enclosing module walk. A
recursive edge cannot restart an active range. Check any provisional
recursive operand against the joined result before publication.

Keep the producer's outstanding normal-completion obligation separate
from its scalar type. A typed dependency alone cannot prove a normal
exit through a cycle. A caller can use a completed proof in the existing
[completion check](../booter/cod/semantics/CompletionChecking.cod).
The trusted seed can collect a fresh selected definition ahead of its
cursor. Its completed result is shared by later calls, while arguments
and effects still belong to each invocation. See the
[scalar examples](../workloads/level-2/tail-transfer/README.md#inferring-scalar-results).

## When to visit again

Start with the missing fact and the consumer that could observe it. Record
the dependency where it arises. Complete or propagate that fact along those
edges. A consumer, fallback or scheduler must have no route to restart the
producer from the program entry. Across revisions refresh affected facts
and keep results whose dependencies are still valid.

Share a walk only when its start sites, order, branch choices and stop
conditions agree by construction. Otherwise give each check its own cursor
over stable edges. For example, reporting the next independent body after
a rejection must remain possible even when emission has stopped. Prefer
ordered passes while they deliver the required result. Introduce a queue
when a concrete dependency needs it. Persistent stage caching also needs
evidence of valid reuse and a workload that benefits.

For example, [published family rows](../booter/docs/ModuleGraph.md#checking-imported-fixed-ordinary-overloads)
can supply checked shapes and identities to many calls. Each call still has
its own operands and ranking. Stop an exact identity lookup once the
result is fixed. Do not apply that stopping rule to an overload search
where another applicable method could change the answer.

## Failure and coverage

Recover with located errors in the expected syntax roles. Keep a failed
initializer from supplying facts to dependent uses. Continue at independent
statements, declarations and modules within the reporting limit. Fail the
compilation and withhold generated outputs even when some checks or a
provider could finish. A completed rejection and a rejection with pending
work carry different information.

* The [seed front end](../seed/lang_frontend.hh) and
  [checked program](../seed/lang_checked_program.hh) retain the facts
  required to translate trusted input. Their success supplies no proof of
  general source soundness.
* The booter's [module graph](../booter/cod/graph/ModuleGraph.cod),
  [declaration demand](../booter/cod/semantics/DeclarationDemand.cod) and
  [lowering](../booter/cod/object/ModuleLowering.cod) illustrate the
  boundary. See [issue 2](https://github.com/e-wrks/cod-seed/issues/2),
  [command comparisons](../booter/docs/CompilerPipeline.md#comparing-the-commands)
  and the [visit storage](../booter/docs/ModuleGraph.md#owners-across-a-visit).
* [Diagnostic callers](../workloads/level-2/diagnostics/) distinguish
  dependent errors, independent later errors and publication. Standalone
  checking distinguishes completed rejection (1) from pending checks (8).
  The hosted path still stops at its first error. Full recovery, independently
  selectable checks and reuse across invocations are separate coverage questions.
