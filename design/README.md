# Compiler engineering decisions

The C++ seed translates trusted CoD source. The CoD booter checks programs,
including its own source. These notes explain how both compilers implement the
[released language contracts](https://github.com/e-wrks/cod-lang/releases).
Use them when changing a representation or reviewing a path from the caller
to generated code.

| Topic | Review question |
| --- | --- |
| [Owner-relative references](OwnerRelativeReferences.md) | How can a pending write and a later read share one owner yet reach different targets after growth? |

For stage-specific details, see the [compiler pipeline](../booter/docs/CompilerPipeline.md),
[module graph](../booter/docs/ModuleGraph.md) and [native interfaces](../booter/docs/LLVMInterop.md).
The [workloads](../workloads/) carry the executable examples and replay instructions.

## Keeping a decision useful

Development updates the relevant topic when an implementation choice changes.
Design reviews the reasoning, affected callers and evidence with the change.
Keep the current decision in one place. A new example or a different helper
usually belongs in the existing topic.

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
