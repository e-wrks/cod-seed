# Compiler engineering decisions

The C++ seed translates trusted CoD source. The CoD booter checks programs,
including its own source. These notes explain how both compilers implement the
[released language contracts](https://github.com/e-wrks/cod-lang/releases).
Use them when changing a representation or reviewing a path from the caller
to generated code.

| Topic | Review question |
| --- | --- |
| [Shared semantic graph](SemanticGraph.md) | What can checking add without changing the call a different command executes? |
| [Compiler storage](CompilerStorage.md) | Which IDs and loans survive a nested visit or a table replacement? |
| [Module worlds](ModuleWorlds.md) | Which definition did the caller select, and when is its value ready? |
| [Method selection](Selection.md) | Which binders can be solved, and what proves a requirement stronger? |
| [Scalar values](ScalarValues.md) | Where does a numeral acquire its type, and when can conversion fail? |
| [Execution preparation](ExecutionPreparation.md) | Which body can implement the selected operation, and what evidence must reach it? |
| [Call entry](CallEntry.md) | What does a prepared call retain across rebinding and cleanup? |
| [Result destinations](Results.md) | Which activation receives a return, a transfer or feedback? |
| [Cleanup and failures](Cleanup.md) | Which result, body exception and deferred failures survive the drain? |
| [Owner-relative references](OwnerRelativeReferences.md) | How can a pending write and a later read share one owner yet reach different targets after growth? |
| [Backing and construction](BackingAndConstruction.md) | When is reserved storage ready, and what can a manager recycle? |
| [Graph transfer](GraphTransfer.md) | Which operation writes through a binding, and which one maps a cycle? |
| [Stored graphs](StoredGraphs.md) | What must a new build verify before lending a saved root? |
| [Native providers](NativeBoundary.md) | What crosses a C call, and who disposes of the resource? |
| [Bootstrap and production](BootstrapAndProduction.md) | Which build choices carry over to the first production compiler? |

The linked [CoD v0.7.1 specification](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/README.md) governs the
examples. The notes collect implementation choices by caller, including
decisions recorded without an H number. Coverage describes the particular
paths or revisions cited. Proposals, deferred optimizations and production
plans do not extend what either bootstrap compiler accepts.

For stage-specific details, see the [compiler pipeline](../booter/docs/CompilerPipeline.md),
[module graph](../booter/docs/ModuleGraph.md) and [native interfaces](../booter/docs/LLVMInterop.md).
The [workloads](../workloads/) carry the executable examples and replay instructions.

## Correctness during bootstrap

**Correctness comes first in the seed and booter.** Prefer one clear path
whose behavior a reviewer can trace from the caller to the generated code.
Defer an optimization when it adds cases that make correctness harder to
establish or failures harder to diagnose. Revisit it when a workload shows
a material cost and the alternative preserves the same observable results,
diagnostics and cleanup.

For example, the [owner-relative design](OwnerRelativeReferences.md#how-to-interpret-a-location)
requires an offset even for a lexical target whose address appears stable.
This lets a reviewer follow one selection through calls and growth without
having to prove when a cached address remains valid.

Review what justifies the result. In the [parcel example](ModuleWorlds.md#what-a-shared-lookup-can-lose),
even correct prices can hide a lookup in the wrong module world.
[Using tests to guard a mental model](https://github.com/e-wrks/cod-lang/blob/98eb71d6051c69c68f7037bd344d4540ea48d3a3/design/README.md#when-tests-cannot-settle-a-design-question)
is a serious engineering anti-pattern. Review the rule and the assumptions
in the code and explanation directly. Reuse existing evidence. Add a test
when it exposes an observable fault that existing checks miss and the
expected result follows independently from the contract.

## Keeping a decision useful

When an important choice about representation, algorithms or behavior across
stages is agreed or revised, development records it here promptly. Update the
existing topic or add a topic and link it in the index above. Record an
adopted decision even if implementation is still in progress. Update coverage
and remaining limits as the code changes. Design reviews the reasoning,
affected callers and evidence with the change.

Keep the current decision and its rationale in the topic. Replace superseded
guidance and link supporting evidence. Worklogs can point here and retain
progress and run details. Routine helper changes need no separate note.

* Start with a caller, the result it needs and a counterexample. Link the
  governing specification by version. Identify which choices the compiler makes.
* Explain who establishes each fact, how the next stage uses it and which
  mistakes the representation rules out. Record a material trade-off and
  what evidence would justify revisiting it.
* Map the decision to both implementations. Distinguish the intended design
  from verified coverage and give a reviewer a way to tell the difference.
  Link delivery evidence from the issue, PR or release.

## Starting the production compiler

When work on `e-wrks/cod` begins, start its `design/` directory with the
decisions from this collection that still apply to production callers.
Prefer designs supported by a working implementation and a counterexample
that distinguishes it from a plausible mistake. Carry over the reasoning
and relevant examples, link the source revision and check the contract
against the language release in use. Replace bootstrap paths, restrictions
and transport choices with ones justified by the production compiler.
Maintain the resulting notes in `e-wrks/cod` as that compiler evolves.
