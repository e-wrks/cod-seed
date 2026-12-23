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
