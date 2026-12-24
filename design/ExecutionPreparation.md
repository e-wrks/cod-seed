# Preparing executable paths

A generic reader can accept two different parser receivers under one public
action contract. The factory must check every normal delivery, even if
the caller invokes only one reader. Replacing one return with an unrelated
predicate must fail at the producer. Conversely, two valid receivers may
need different native bodies. One code address cannot describe that promise.

[CoD v0.7.1 action contracts](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#capability-contracts-for-actions) ·
[Named instance dispatch](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#named-instance-dispatch) ·
[Factory example](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/ActionReceiverConstraints.md#what-an-interface-must-retain)

## Separate the semantic choice from its implementation

The [ahead-of-time design](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/AheadOfTimeExecutionPreparation.md#local-micro-dispatch-points)
covers family views (H-375), generic coverage (H-407) and selection inside
a body. These are preparation goals for the supported language. A bootstrap
profile can handle a smaller set of inputs.

* Use the family, interpretation, public contract and evidence established
  for the written call in its [module world](ModuleWorlds.md).
  Keep storage shape independent of the method bodies contributed for
  that type.
* Resolve what follows from static facts. Where a choice legitimately
  depends on runtime data, prepare its alternatives and checks before
  execution. Carry the actual type discriminator through abstract values,
  fields, calls and results. A compact code must resolve unambiguously to
  the intended identity. Preserve equality of actual types even when both
  fall outside a static catalog. An unknown interpretation matters at the
  operation that needs it, which may be later than forwarding a loan.
  A missing interpretation on the [outside-catalog path](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/AheadOfTimeExecutionPreparation.md#type-interpretation-and-generic-contracts)
  requires `StaticallyUnknownTypeException` there. H-396 leaves the
  physical discriminator and calling convention open.
* Emit a direct call when established. Otherwise execute the prepared
  selector at the point that has the evidence. A later read of a mutable
  field needs evidence for the value actually read. Independent field
  operations can share a body with local selections. A joint conversion
  still needs the joint check. Runtime calls and effect installations
  cannot register new methods or request compilation.
* Check recursive components with established interfaces and explicit back
  edges. A seen node alone proves neither body validity nor termination of
  analysis. Establish finite native coverage for admitted operations and
  exits, including [cleanup](Cleanup.md). Recursing at runtime can reuse an
  existing body. Growing type descriptions alone do not require a native
  copy per substitution. Specialize only when required for coverage or
  justified by the workload.

## Lowering checked operations

In [HereSpan](../workloads/level-2/loan-forwarding/HereSpan.cod),
`invoke() {{ read(box) }}` prints the tag **17** and writes **42** into
the array the caller then reads. [HereRecord](../workloads/level-2/loan-forwarding/HereRecord.cod)
does the same through `saved`. Replacing the `using` line with the
declaration of [`invoke`](../workloads/level-2/loan-forwarding/Invoke.cod)
must preserve both results. Under [CoD v0.8.0 direct
lexical access](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Calls.md#direct-lexical-access),
the body still uses the same supplying activation.

**Adopted for the seed, booter and planned production compiler.** Make
declaration origin unobservable by type throughout execution preparation,
lowering and code generation. Project the facts for each use from the
[shared semantic graph](SemanticGraph.md#what-a-command-may-change) at
the existing completion point. Give each decision only its required
inputs. Exclude origin flags, call variants that encode the selection
route, module numbers, raw declaration rows and helpers that can choose
between source and published tables.

| Operation | What the consumer receives |
| --- | --- |
| Synchronous capture | The [live slot or saved selection](CallEntry.md#stored-selections-and-live-slots), actual owner, layout and access. Check initialization in the supplying activation. Read the current offset from a live slot at each use. |
| Scoped procedure replay | One ordered range of required symbol identities. Preserve when values are saved and restored. |
| Call or forwarding | A prepared entry or the checked dispatch alternatives in order, with receiver, argument and result conventions, effects and cleanup edges. |
| Construction, projection or transfer | The completed shape, reservation order and physical layout, including field offsets, widths, sum tags and exception payloads. |
| Enum conversion | The same [enum domain](ModuleWorlds.md#inputs-to-semantic-checks) used for checking, including backing and canonical codes. Keep exact conversion and failure at the assertion site. |
| Callable stored in a graph node | The [selection tag](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Regions.md#executable-identity-in-graph-nodes) and separate receiver edge. Preserve [compatibility checks](StoredGraphs.md#prepare-the-evidence-on-both-sides) for every required interpretation. |

Keep syntax sites, opaque declaration identities and prepared entries
distinct in the types. For example, a direct call takes an entry.
It cannot take a method number and a flag telling the emitter whether
to add the current unit's base. If numbering must wait, retain a typed
reference to the selected entry. Assembly can assign physical numbers
and resolve opaque source sites. Give C providers the canonical ABI name.
These tasks cannot change the selection. Preserve different interpretations
of [one identity](ModuleWorlds.md#what-a-shared-lookup-can-lose).

**Synchronous capture.** Both [e4d1d70 booters](https://github.com/e-wrks/cod-seed/blob/e4d1d70ecb208c7806492e074f532256537b8fdf/booter/cod/object/HereObjectPlan.cod#L860-L864)
passed declaration and provider checks. Direct and re-exported selections
gave **17 42**. With the declaration beside the caller, lowering failed
at `box` (18:22) or `saved` (15:22). The [ab0cf0e seed](https://github.com/e-wrks/cod-seed/blob/ab0cf0ea1a9881824ef1034938d7ba17de2dc873/seed/lang_llvm.hh#L3067-L3085)
translated all three forms successfully.

The split also occurs with two callers of one definition. Give each
caller an array filled with 17. Both use `invoke() {{ behave @print(xs[0]) }}`.
At 57b2c31 only the caller beside `invoke` failed to lower. Writing 41
instead must update the caller's array, and a readonly target must still
reject the write. See CoD v0.8.2 [direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#direct-lexical-access).

The [outline planner](../booter/cod/object/HereObjectPlan.cod) projects
`CaptureSupply` from the checked launch and the timing of the use.
An immediate ordinary use can take a loan. A prepared argument or a
delayed block in the callback's own full scope still has a live supplier
through that call. For the one-input object loan, require the checked
wrapper and launch. A deferred launch cannot establish synchronous
access. Keep [actions attached to the supplier](Cleanup.md#defer-destination-and-repetition)
on their own drain.

Use that evidence for eligibility, owner collection and the guard on
the supplying slot. A direct descriptor checks a guarded binding at
preparation. A relay still needs its own readiness proof. For a
bits-only record the [operand checker](../booter/cod/semantics/OperandChecking.cod)
projects the completed layout onto the formal or the successful
construction. A captured local must match the construction's nominal
target and owner. The [same-definition checks](../workloads/level-2/loan-forwarding/README.md#synchronous-capture)
also cover rebinding, repeated entry, forwarding and both cleanup times.

Migration of other operations remains open. Migrate each producer with
its consumers. Reuse existing plans and dependency edges without
another resolver, graph walk or runtime flag.

### Optional constructor cases and aggregate operations

An unrelated loan can require word placement in a scope where an
ordinary [bits product](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#bits-payloads)
already has a checked layout. Writing the middle field must print
**7 59 19** with or without the loan of `n`.

```cod
default UInt64
using symbol "std:io" @print
data Cell { left:UInt64, value:UInt64, right:UInt64 }
proc demo() -> void {
    val n <- 0:UInt64
    const ref live = n
    ref row = make Cell { value <- 41:UInt64; left <- 7:UInt64; right <- 19:UInt64 }
    ref mid = row.value
    mid <- 59:UInt64
    behave @print(row.left)
    behave @print(row.value)
    behave @print(row.right)
}
demo();
```

**Adopted for the seed, booter and planned production compiler.**
Confine raw lookup to the existing preparation step for each use.
Give [reference identity checks](OwnerRelativeReferences.md#reference-identity-and-absent-targets),
placement and emission only the checked alternatives they consume.
Keep the tables and unchecked indices out of those decisions.

In the booter, `cases.size` bounds the syntax prefix of both
[`ConstructorCaseFact`](../booter/cod/semantics/CaseSchemas.cod) and
[`ObjectAggregateOperation`](../booter/cod/object/AggregateObjectPlan.cod)
tables. Appended layout recipes have their own indices. Check syntax
membership before reading a row, including a linked construction or
receiving binding. For an optional lookup outside that domain, supply
`NoConstructorCase` or `NoObjectAggregateOperation` without indexing.
Neither alternative carries a site. If an operation requires layout
evidence that preparation cannot supply, diagnose it at the use.

Preserve independently proved placement. For an ordinary braced product
without explicit placement, the checked product kind and nonzero
`product_words` can establish the word layout directly. Check for
array headers only on a matching record operation. Give the
[name emitter](../booter/cod/object/ModuleLowering.cod) the proved
extent from the binding so it never needs to look up the construction
again. Here the three lexical words occupy 24 bytes. Keep the actual
layout for backed records and C storage. Reuse the existing walk,
emitter and calling convention without allocating a plan for every body.

**Evidence at [f0cb345](https://github.com/e-wrks/cod-seed/commit/f0cb345b85e574c2d1995defdcb9eedca8c80cbb).**
Both booters passed declaration and C provider checks, then indexed
an empty table in [word placement](https://github.com/e-wrks/cod-seed/blob/f0cb345b85e574c2d1995defdcb9eedca8c80cbb/booter/cod/object/LexicalSpanPlan.cod#L126-L161).
Allowing the ordinary construction exposed the next lookup at the
binding in `array_record_construction`. Guarding placement exposed
[extent selection](https://github.com/e-wrks/cod-seed/blob/f0cb345b85e574c2d1995defdcb9eedca8c80cbb/booter/cod/object/ModuleLowering.cod#L6411-L6438).
The combined trial restored **7 59 19**. Across 59 callers without
views it recovered 36 executions and 12 located diagnostics, preserving
ten successes and one refusal. All 46 successes matched hosted execution
on independent bitcode and object links. This isolated trial tested
the guards only. The typed interfaces and paired verification remain open.

### Capturing and forwarding actual owners

In the [two-activation caller](OwnerRelativeReferences.md#actual-owner-identity-and-storage-access),
make `same` a void procedure, call it as `same(a,b)` and put only its first test in
`invoke() { ... }`, with `proc invoke(here body() -> void) -> void { body() }`.
Expect **91** even though the callback never reads `p` or `q`.
The same obligation applies to a scoped handler. With
`proc symbol @quote() -> UInt64`, this body of `same` must also print **91**.

```cod
effect proc @quote() -> UInt64 {
    if (L is R) { return 41:UInt64 }
    return 91:UInt64
};
behave @print(behave @quote())
```

**Adopted for the seed, booter and planned production compiler.**
Use the same checked operands for capture planning and comparison.
For each role needed at execution, supply the binding from the
activation that established it.
An owner use alone creates that demand, including R in `p is null in R`.

* In the booter pass both roles of [`OwnerTest`](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/booter/cod/semantics/OperandChecking.cod#L37645-L37658)
  to the existing
  [here](../booter/cod/object/HereObjectPlan.cod) and
  [scoped procedure](../booter/cod/object/ScopedObjectPlan.cod) planners.
  Reuse their owner entries, slot guards and relays. Bind the incoming
  slots before selecting any backing. Respect the [owning drain](Cleanup.md#defer-destination-and-repetition)
  when the use is delayed. An action that drains in the supplier uses
  the binding there. A local drain needs the binding in the callback.
* Forward the original owner binding through arguments, results,
  installed effects and nested calls. Use the same typed identity
  projection for `is`, `is not` and matching a pending result owner.
  In the [seed](../seed/lang_llvm.hh) keep the actual owner in the
  receiving role even when a reference slot supplies a span controller
  for access. Apply this to prepared arguments and saved loans too.
* When a reference is needed, retain the [live slot or saved selection](CallEntry.md#stored-selections-and-live-slots)
  with its owner, position and physical layout through growth. Absence
  removes only the position. A checked
  synchronous capture for a nullable comparison can supply the selection
  without proving presence or permitting a target read. Check each use
  independently. Reuse the existing traversal and calling convention.
  No runtime identity table is needed.

**Coverage at [6c8cffd](https://github.com/e-wrks/cod-seed/commit/6c8cffd9e00a5a7ca128e8c5422f73649495ea55).**
Both examples gave **41** hosted and via bitcode. Independently linked
objects stopped with signal 11. The outlines read two uninitialized
owner slots. Reading both formals first supplied the missing captures
but left the wrong comparison. A disposable driver using the existing
identity projection and both capture planners passed 48 cases in five
modes, including independent links. This was a feasibility check only.

One forwarding gap survived the trial. Give `same` two `const String`
inputs in L and R, return `p` as `ref const String in L` and keep only the
deferred owner test before the return. Passing `argv[0:UInt64]` and
`"xyz"` in either order must print **91**. The seed gave **91**.
Both booters gave **41** because [call preparation](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/booter/cod/object/ModuleLowering.cod#L1235-L1281)
sent three zero words for each external owner. Two literals or two uses
of the same argument gave **41** on all three.

### Comparing saved reference selections

The right operand can move the backing after the left selects a
target. Both selections below still denote `a`. Expect **71 41**.

```cod
default UInt64
using symbol "std:io" @print
array Growth[UInt64]:UInt8
proc demo() -> void {
    val a <- 17:UInt64
    ptr p:UInt64 = a
    if ({ p } is {
        behave @print(71:UInt64)
        const ref more = make Growth(1048576:UInt64, 7:UInt8)
        assert more[1048575:UInt64] == 7:UInt8;
        p
    }) { behave @print(41:UInt64) } else { behave @print(91:UInt64) }
}
demo();
```

Apply the [reference identity rule](OwnerRelativeReferences.md#reference-identity-and-absent-targets)
to both operands. Evaluate once, left to right. If the left completes,
save its actual owner and selection before starting the right.
Preserve effects, departures and cleanup for admitted comparisons.
A rebind on the right cannot change the saved left selection.
The [new static requirement](https://github.com/e-wrks/cod-lang/issues/160)
excludes unproved owner equality before emission. An explicit owner test
can still branch at runtime.

Reuse the booter's [`WordPosition`](../booter/cod/object/LexicalSpanPlan.cod)
and the seed's [`TargetLocator` selected from a `ReferenceSlot`](../seed/lang_llvm.hh).
Keep the actual owner and physical layout even when the offset is
absent. Use the existing [owner and locator comparisons](../booter/cod/object/ModuleLowering.cod)
for compatible representations. Keep proved fixed places in their
direct representation.
Comparison needs no payload read or managed address resolution.
Ordinary checks on the way to a target still apply. This requires
no extra traversal, runtime identity table or change to the calling
convention.

Under [v0.8.3](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Source.md#symbolic-tokens-and-operations),
the [scalar identity workload](../workloads/level-2/array-element-loan/README.md#comparing-scalar-reference-selections)
exercises the retained selection on both sides of a comparison. In the
[seed](../seed/lang_llvm.hh) a named lexical slot supplies its actual
owner separately from the offset. A branch joining placed scalar loans
requests a position from the reached arm, including before cleanup.
The [booter](../booter/cod/semantics/OperandChecking.cod) requests a
selection at the two operand sites. A checked nullable formal can supply
that particular synchronous comparison through its live slot. This
permission establishes no payload access. The [emitter](../booter/cod/object/ModuleLowering.cod)
receives an actual owner word when the checked roles need a runtime
comparison. Equal roles still require comparing the two targets.
The distinct owner-only tests and external text paths above remain
separate work.

**Coverage at [6c8cffd](https://github.com/e-wrks/cod-seed/commit/6c8cffd9e00a5a7ca128e8c5422f73649495ea55).**
Both booters rejected the scalar pair. The seed gave **71 41** with
eight elements and index seven. With [one observed move](../workloads/level-3/fixity-expressions/observe_move.c)
it gave **71 91** because [emission](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/seed/lang_llvm.hh#L6384-L6414)
compared two resolved addresses. Saving `ptr kept:UInt64 = p` before
growth and testing `kept is p` afterward preserved **71 41**.
Check the same distinction for a [regional row field](../workloads/level-2/array-element-loan/RegionalField.cod)
at both backing widths. Rebind `p` on the right to another row with
equal bits. A tail of `kept` must compare equal and a tail of the
rebound `p` must compare unequal.

### View fields with an empty aggregate plan

Give `Cursor[owner L, owner P]` a readonly source in L and a writable
destination in P. A reader in `Read.cod` lends both targets to `take`,
which writes `b.atom <- a.atom`.

```cod
export proc read(view it:Cursor[L,P]) -> void forall[const owner L, owner P] {
    take(it.dest, it.source)
}
```

Under [CoD v0.8.3 lexical records](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#lexical-records),
bind `source` to `h.item` and `dest` to `g.other` in distinct regions.
In the order `g.other`, `g.item`, `h.item`, `h.other`, the four atoms
must change from **59 41 17 73** to **17 41 17 73**. Requiring
`Cursor[P,P]` at the reader must reject those distinct owners at the call.

**Adopted for the seed, booter and planned production compiler.**
Use the [checked view component](ModuleWorlds.md#selecting-a-view-component)
and [its live slot](OwnerRelativeReferences.md#owners-of-view-components)
through ordinary field emission. A borrowed product can require its
own target without any inline product operation at the projection.

Apply the [same typed lookup rule](#optional-constructor-cases-and-aggregate-operations)
to inline, indexed and formal placement. An absent entry supplies no
placement evidence. Preserve the checked word position and actual owner.

At [f0cb345](https://github.com/e-wrks/cod-seed/blob/f0cb345b85e574c2d1995defdcb9eedca8c80cbb/booter/cod/object/ModuleLowering.cod#L18533-L18560)
both booters accepted declaration and provider checks, then tried to
read site 40 from zero rows during emission. Adding an unrelated region
in `Read.cod` hid the failure. In an isolated trial, guarding only
[inline and indexed placement](https://github.com/e-wrks/cod-seed/blob/f0cb345b85e574c2d1995defdcb9eedca8c80cbb/booter/cod/object/LexicalSpanPlan.cod#L511-L543)
exposed the same missing site in [formal placement](https://github.com/e-wrks/cod-seed/blob/f0cb345b85e574c2d1995defdcb9eedca8c80cbb/booter/cod/object/LexicalSpanPlan.cod#L548-L565).
Checking both domains restored the write and the owner diagnostic.
The trial tested the guards only. Apply the same typed boundary to
uncalled readers without allocating a plan for every body. A marker of
**91** confirms that the entry ran. Invoke the reader to establish
which target changed.

## Which family can supply a body?

[Dotted selection](../workloads/level-2/dotted-selection/) gives 93 via
the defining module. Looking for a helper on the route of a re-export
could give 54. An explicit selection gives 97. Retain enough information
to distinguish these cases before lowering any receiver.

* For an instance call, check the abstract promise and nominal conformance.
  The actual receiver supplies the implementation family. Use receiver
  and argument specificity, trying fixed methods before variadic methods
  and concrete implementations before abstract defaults in each group.
  Check the winner against every applicable requirement. One body can
  fulfill distinct promises. Incomparable defaults remain ambiguous.
* For a [named dotted call](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#named-dotted-calls),
  try the caller's free family only if no member applies. If that tier
  has no applicable method either, try the public free family in the
  receiver's defining module. Keep the receiver as the first prepared
  operand. Stop at an ambiguity or failed check. A bare free call has
  no such receiver lookup.
* For [type-qualified calls](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#c3-for-type-qualified-calls),
  select the signature on explicit arguments first. Compute C3 using the
  final parent lists in the receiving world with the direct storage parent
  first where present. Merge ancestor orders and the direct list by taking
  the first head absent from every tail. Reject cycles, duplicate parents
  and a blocked merge. Use the first body for the selected signature and
  keep the position for cooperative `super::`. C3 cannot settle an overload
  ambiguity or order ordinary instance defaults. See the
  [tariff callers](../workloads/level-2/type-qualified/).

## Boundaries of a successful build

Distinguish a proved source error, an exhausted analysis resource and a
specific unsupported construct. Report the active obligation and its site.
A limit on analysis cannot decide that a program is invalid or that a
recursive call never terminates. See [coverage and diagnostics](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/AheadOfTimeExecutionPreparation.md#analysis-limits-and-concrete-diagnostics).

Compiler analysis, explicitly requested compile-time evaluation and execution
of the emitted program have different effects. The [statement guard](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/TypeLevelProgramming.md#bootstrap-and-production-compilers)
around the vector bounds check illustrates the bootstrap boundary. Both
readers skip the quoted fragments and retain the ordinary check. A vector
with one live element and two backing slots must still reject index 1
before lending it. This path supplies no general type evaluation engine.

## Sharing native bodies

H-143 selects direct LLVM lowering for the bootstrap implementation.
Preserve checked source facts independently of derived text and bitcode.
H-144 and H-145 keep implementation and verification focused.
Use the standard pipeline. A second backend or a custom optimizer would
add another path to reconcile before a caller needs it.

Form the complete dependency view before preparing entry-driven execution.
Keep recursive calls as edges to existing bodies. Share a body only when
the relevant world, signature, representation and completion agree or
the body takes the necessary distinctions as inputs. Keep aliases, actual
owner grants, callable selections and cleanup visible where they matter.
A cancelled installation can still have an effectful operand. Removing
the write alone cannot establish that the operand or its code is dead.
Use actual entry and callback roots to assess emitted reachability.

H-141 permits initial procedure expansion while code size stays reasonable.
Keep whole-program call checks even when inlining removes a native call.
Defer extra machine-code sharing machinery until a workload justifies it.
Compare deep and branching workloads before changing the sharing policy.
Separate receiver construction and copying from repeated invocation.
Measure compilation, IR and native artifact sizes and execution on the
same inputs. For the numerical gather, compare named numeric boundaries
and an independent calculation over separate arrays. Repeating the same
path with more spellings does not check different arithmetic.
[Build organization](BootstrapAndProduction.md) can change independently
of which source bodies a caller selects.

## Implementation and limits

The [seed](../seed/lang_seed_bodies.hh) prepares the trusted calls it
translates. The booter has [generic body checks](../booter/cod/semantics/GenericBodyChecking.cod),
[action requirements](../booter/cod/semantics/ActionRequirements.cod) and
[stable selections](../booter/cod/graph/StableActionSelections.cod).
Compare [action invocation and limits](../workloads/level-3/action-invocation-and-dispatch/),
[factory results](../workloads/level-3/action-factory-results/) and
[quoted guards](../booter/docs/CompilerPipeline.md#quoted-statement-guards-in-bootstrap).
These are specific paths. General outside-catalog interpretation, all
recursive substitutions and automatic specialization remain unverified.
