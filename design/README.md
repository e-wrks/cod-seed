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
| [Module worlds](ModuleWorlds.md) | Which interpretation did the caller select, and [what can the checker see](ModuleWorlds.md#no-cross-module-semantics)? |
| [Method selection](Selection.md) | Which binders can be solved, and what proves a requirement stronger? |
| [Scalar values](ScalarValues.md) | Where does a numeral acquire its type, and when can conversion fail? |
| [Array counts and iteration](ArrayIteration.md) | Which axis supplies the count and what survives until the next visit? |
| [Execution preparation](ExecutionPreparation.md) | Which body can implement the selected operation, and [what can lowering and code generation see](ExecutionPreparation.md#lowering-checked-operations)? |
| [Call entry](CallEntry.md) | What survives rebinding and cleanup, and [which symbols are supplied after a branch](CallEntry.md#effect-supply-at-joins)? |
| [Checking composed actions](ComposedActions.md) | How can a correct scalar answer hide selection of the wrong receiver or owner? |
| [Result destinations](Results.md) | Which activation receives a return, a transfer or feedback? |
| [Cleanup and failures](Cleanup.md) | [Which scope drains repeated registrations](Cleanup.md#defer-destination-and-repetition), and which results and failures survive? |
| [Owner-relative references](OwnerRelativeReferences.md) | How can a pending write and a later read share one owner yet reach different targets after growth? |
| [Backing and construction](BackingAndConstruction.md) | How are [nested initializers](BackingAndConstruction.md#nested-construction) checked, how does a [reservation survive growth](BackingAndConstruction.md#preserve-the-reservation-through-initialization) and what can a manager recycle? |
| [Backing growth](BackingGrowth.md) | How can a suspended caller find its row after growth or a failed reservation? |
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

## Where to maintain a decision

* [CoD language design](https://github.com/e-wrks/cod-lang/tree/main/design) explains why a program means what it does.
  Cite the released specification for the required behavior. Keep source
  examples, counterexamples and unresolved language alternatives there.
* Maintain the bootstrap implementation choice here. Explain what the
  checker records, how lowering uses it and what would justify a different
  design. Use stage documentation for detailed interfaces. Keep replay
  commands and results with their workloads. Link to the relevant section
  from a language discussion instead of maintaining two accounts.
* For an observation about a particular build, link the revision that
  produced it. For current engineering guidance, link the maintained topic.
  Before retiring an older account, check that the decision, evidence,
  limits and open questions can still be found. Preserve published versions.
* [Production plans](BootstrapAndProduction.md#agreed-production-direction)
  describe a future compiler. Keep its roadmap in the language project
  until the production repository exists. At that point
  [reassess each applicable choice](#starting-the-production-compiler)
  and maintain the production design in `e-wrks/cod/design/`.

## Correctness during bootstrap

**Correctness comes first in the seed and booter.** Prefer one clear path
whose behavior a reviewer can trace from the caller to the generated code.
Defer an optimization when it adds cases that make correctness harder to
establish or failures harder to diagnose. Revisit it when a workload shows
a material cost and the alternative preserves the same observable results,
diagnostics and cleanup.

**Forbid [module identity](ModuleWorlds.md#no-module-identity).**
Never assign an identity to a module, even during module world formation.
The module world determines availability. Compare concrete nominal types
by type UUID alone. Keep source locations, visit rows and layouts out of
that comparison.

**Keep module information and availability out of [layout selection](BackingAndConstruction.md#inputs-to-layout-selection).**
Give the selector access only to the concrete representation after
substitution and the actual storage conditions. Enforce the boundary
through its input types.

**Forbid [cross-module semantics](ModuleWorlds.md#no-cross-module-semantics).**
Only module world formation may distinguish imported and local declarations.
Restrict [each check](ModuleWorlds.md#inputs-to-semantic-checks) to
the selected facts and permissions. Restrict [lowering and code generation](ExecutionPreparation.md#lowering-checked-operations)
by type to the resulting checked operations and prepared inputs. Remove
access to origin through tables and helpers as each consumer migrates.
Preserve the selected interpretations in the fused world.

**Check [view components](ModuleWorlds.md#selecting-a-view-component)
through the receiver's checked type and slot layout.** A `val` uses
the live record slot. A borrowed component also requires its
[actual target owner](OwnerRelativeReferences.md#owners-of-view-components).
Use the same [resolved view type](ModuleWorlds.md#resolving-a-view-annotation)
for explicit bindings and result declarations. Check actual owners
separately from nominal identity and share [fresh result delivery](Results.md#delivering-a-fresh-view-result)
across labelled returns and forwarding. Resolve zero, one and two
[declared owner positions](ModuleWorlds.md#declared-owner-positions-in-a-view)
uniformly. Bind [actual owners](OwnerRelativeReferences.md#binding-actual-owners-of-a-view)
at the call. Two positions may share one owner.
Keep [view field emission](ExecutionPreparation.md#view-fields-with-an-empty-aggregate-plan)
on the receiver's checked layout.

**Confine [optional plan lookups](ExecutionPreparation.md#optional-constructor-cases-and-aggregate-operations)
to preparation.** Give [reference identity checks](OwnerRelativeReferences.md#reference-identity-and-absent-targets),
placement and emission only the checked cases and operations or their
explicit absence. Preserve an ordinary product's checked layout through
construction, binding and later use.

**Before CoD 2.0, do not develop or enable any optimization that depends
on escape analysis.** This applies to the seed, the booter and the planned
production compiler, including optimized builds. A measured speedup does
not override this rule. Prefer one implementation whose correctness is
clear from the source operation. Remove existing branches that rely on
inferred non-escape. Keep required owner, access and lifetime checks.
See [managed targets](OwnerRelativeReferences.md#managed-targets-before-cod-20)
and [arrays](OwnerRelativeReferences.md#managed-array-storage).

**Forbid [address-to-offset conversion](OwnerRelativeReferences.md#no-address-to-offset-conversion)
in the seed, booter and planned `e-wrks/cod` compiler.** A resolved
payload address serves only the immediate read or write. It carries
no evidence of target identity and cannot supply a managed offset,
even with an unchanged base. Never prepare a managed address for later use.
Retain the [typed owner-relative selection](OwnerRelativeReferences.md#no-early-address-preparation)
or the live binding slot required by the operation. Restrict
[offset sources](OwnerRelativeReferences.md#sources-of-managed-offsets) by type
throughout preparation, forwarding and [return](Results.md#returning-a-managed-reference).
Carry the [original reservation](BackingAndConstruction.md#preserve-the-reservation-through-initialization)
through initialization to [reference receipt](OwnerRelativeReferences.md#receiving-a-reserved-target).

**Prove [effect supply](CallEntry.md#effect-supply-at-joins) per canonical
symbol and kind.** For every effect binding, use existing control-flow
and scope facts to check every path reaching a use. Give
[availability and the selected target or activation](CallEntry.md#binding-availability-and-activation)
distinct types. For [deferred work](CallEntry.md#effect-supply-for-defer),
check argument preparation at registration and execution at the
[owning drain](Cleanup.md#effect-supply-during-cleanup). Follow
[pending actions](Cleanup.md#pending-actions-across-control-transfers)
through `finally`, `fallthrough` and `break` to their actual destinations.
On [loop edges](CallEntry.md#effect-supply-on-loop-edges), follow
`continue` to the next step and a loop `break` to its exit. A failed
[repeated registration](Cleanup.md#pending-actions-in-loops) leaves
earlier actions pending at their own drains.

**Check [normal completion](Results.md#proving-normal-completion) at the
destination.** For `if`, `case` and `try`, distinguish reachability,
the [outcome after cleanup](Cleanup.md#branch-transfers-through-cleanup)
and the evidence that the receiving expression or invocation completes.
Keep unresolved paths distinct from unreachable ones.

**Infer [scalar](Results.md#inferring-scalar-results-from-normal-completion)
and [`void`](Results.md#inferring-void-from-normal-completion) results from
the same independent normal completions.** Use the ordinary result checks.
Keep a [pending call result](SemanticGraph.md#pending-call-results) distinct
from either established contract. Complete dependent uses with the
producer's actual result even when a caller discards it.

**Share [scalar result checks](Results.md#joining-scalar-branch-results)
across `if`, `case` and `try`.** Carry the [declared type](ScalarValues.md#declared-result-context-in-branches)
to bare numerals before defaulting. Preserve nominal identity and units.
Convert the selected value at delivery under the ordinary numeric rules.

**Check [enum cases](ScalarValues.md#checking-enum-cases) with the
subject's [selected domain](ModuleWorlds.md#selecting-an-enum-domain).**
Use the ordinary operand check in every command. Count aliases once
per canonical value within the nominal type. Preserve a borrowed
subject's live target when a guard resumes the scan.

**Route local transfers to their checked destinations.** Share
[body parsing and name resolution](CallEntry.md#control-targets-in-loop-bodies)
across loop headers. Track [advance and exit](Cleanup.md#advancing-and-exiting-a-loop)
independently through cleanup. In [`here` callbacks and deferred blocks](Cleanup.md#local-transfers-in-callbacks-and-deferred-blocks),
retain the active cleanup boundary with the local destination. Preserve
[feedback, call completion and supplier return](CallEntry.md#control-destinations-in-a-here-callback).

**Receive [deferred calls](CallEntry.md#receiving-deferred-calls) through
the ordinary call receiver.** Make the full outcome mandatory for calls
that can carry a `here` departure, even when the value is discarded.
Use the [existing cleanup continuation](Cleanup.md#outward-returns-during-cleanup)
to deliver outward returns and failures to their actual destinations.

**Make [discard and reception](Results.md#discard-and-reception) exclusive
in the compiler types.** Only `Receive` carries a result projection.
`Discard` adds no address resolution or target read. Preserve the
[accesses required by the operation](OwnerRelativeReferences.md#required-accesses-when-discarding),
its effects and cleanup. [Prepare the use](SemanticGraph.md#preparing-branch-results)
before checking [nested `if`, `case` and `try` arms](Results.md#discard-through-nested-branches).
Check normal completion in both modes. Join payload types only for a receiver.

**Bind physical layout to the owner and offset.** A [managed locator](OwnerRelativeReferences.md#layout-belongs-to-the-selected-target)
must require all three in its compiler type. Use that layout for both
the extent check and the access. Preserve it across copies, captures,
calls and results. Every continuing arm delivering a [managed borrow](Results.md#borrowed-branch-results)
must supply the complete selection at each join, including nested
`case` and `if` results with only one continuing arm. Share that selection
path for [reference initialization and rebinding](Results.md#reference-initialization-and-rebinding),
even when the assignment result is discarded.

**Share [readonly indexed argument checks](CallEntry.md#readonly-arguments-from-indexed-rows)
for inline rows and [reference elements](CallEntry.md#readonly-arguments-from-reference-arrays).**
Pass the [inline row](OwnerRelativeReferences.md#retaining-an-indexed-row)
or [target selected through the slot](OwnerRelativeReferences.md#receiving-a-reference-array-element)
through ordinary reference reception. Preserve its actual owner, offset
and layout across later arguments, entry and forwarding.
For [arguments sharing an owner](CallEntry.md#reference-arguments-with-a-shared-owner),
check one actual owner binding and require [storage evidence for each target](OwnerRelativeReferences.md#storage-access-for-each-borrowed-target)
by type. A fixed sum and an indexed row can share that binding.

**Share [indexed selection](ArrayIteration.md#indexed-value-transfer-and-reference-binding)
across loans, value transfers and reference bindings.** Distinguish
[inline element positions, reference slots and selected target offsets](OwnerRelativeReferences.md#inline-elements-and-reference-slots)
by type. A saved loan follows its original target through backing movement
and rebinding of the source slot.

**Keep [rebinding permission](OwnerRelativeReferences.md#rebinding-permission-belongs-to-the-slot)
on the destination slot.** Exclude it from the types used to decide
target storage and reference representation. Fixed and rebindable slots
use the same owner, offset and layout mechanism.

**Keep the owner and layout through null.** Use the same typed selection
for [`ptr` initialization and rebinding](OwnerRelativeReferences.md#pointer-initialization-and-rebinding)
and for [copies, captures and forwarding](OwnerRelativeReferences.md#pointer-copies-captures-and-forwarding).
Only the relative position can be absent.

**Distinguish [actual owner identity](OwnerRelativeReferences.md#actual-owner-identity-and-storage-access)
from the storage controller by type.** Use one owner comparison for
`L is R`, pending return patterns and [reference identity](OwnerRelativeReferences.md#reference-identity-and-absent-targets).
[Capture and forward](ExecutionPreparation.md#capturing-and-forwarding-actual-owners)
the required bindings even when no target is read. For `p is p`,
`p is null` and `is not`, share operand checking and preserve
[saved selections](ExecutionPreparation.md#comparing-saved-reference-selections)
through rebinding and backing growth.

**Distinguish live bindings from saved references by type.** For
[managed captures](CallEntry.md#stored-selections-and-live-slots) use a
`ReferenceSlot` to follow the supplying binding, including a
[nullable slot](CallEntry.md#capturing-a-nullable-binding). Use a
`TargetLocator` for a saved selection, including permitted absence.

**Keep the array index type out of element storage and reference decisions.**
Enforce the [separation through compiler types](ArrayIteration.md#index-types-and-element-representation).
Pass the checked ordinal to the displacement calculation and derive
stride from the element layout.

For [thread-local bindings](CallEntry.md#thread-local-slots-and-variable-length-state),
fix each slot's size and alignment at compile time and prefer static native
TLS allocation. A platform fallback changes how the thread gets the slot.
The slot still has a fixed layout. Keep growing data outside it.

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
Carry the [prohibition on module identity](ModuleWorlds.md#no-module-identity),
the [layout input rule](BackingAndConstruction.md#inputs-to-layout-selection),
the [module-world boundary](ModuleWorlds.md#no-cross-module-semantics),
the [pre-2.0 restriction](#correctness-during-bootstrap), the
[managed reference rule](OwnerRelativeReferences.md#no-early-address-preparation),
the [ban on address-to-offset conversion](OwnerRelativeReferences.md#no-address-to-offset-conversion),
the [reservation rule](BackingAndConstruction.md#preserve-the-reservation-through-initialization),
the [required target layout](OwnerRelativeReferences.md#layout-belongs-to-the-selected-target),
the [slot permission rule](OwnerRelativeReferences.md#rebinding-permission-belongs-to-the-slot),
the [branch result rule](Results.md#borrowed-branch-results),
the [capture decision](CallEntry.md#stored-selections-and-live-slots)
and the [index type rule](ArrayIteration.md#index-types-and-element-representation)
into both `cod` and `cfe` from their first milestone.
Prefer designs supported by a working implementation and a counterexample
that distinguishes it from a plausible mistake. Carry over the reasoning
and relevant examples, link the source revision and check the contract
against the language release in use. Replace bootstrap paths, restrictions
and transport choices with ones justified by the production compiler.
Maintain the resulting notes in `e-wrks/cod` as that compiler evolves.
