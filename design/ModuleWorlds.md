# Source grouping, identities and module startup

[Freight](../workloads/level-2/declaration-identities/Freight.cod) explicitly
shares `ByWeight::cmp`. Reaching it through `FreightOrder::cmp` preserves its
family UUID. A separate volume comparison with the same short name must
stay distinct. If a helper already grouped an expression using that family,
importing the helper cannot give its operators new parentheses.

[CoD v0.7.1 fixity](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Source.md#user-defined-infix-fixity) ·
[Defining keys](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Modules.md#stable-uuid-derivation) ·
[Receiving world](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Modules.md#a-type-in-the-receiving-module-world) ·
[Entry and lifetime](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Modules.md#entry-and-lifetime)

## From text to a selected definition

1. Retain source spans while decoding Unicode scalars. Consume a complete
   symbolic token. For `甲⊗+乙`, knowing `⊗` and `+` gives no permission to
   split `⊗+`. Keep comments, reserved spellings and grammar markers
   distinct from vocabulary lookup. Group expressions with the visible
   family's declared precedence and associativity before type selection.
   Preserve that grouping through a re-export.
2. Establish identities at definitions. Retain the defining key and its
   UUID through publication. Keep family and method definition identities
   distinct. Recreating the key restores the UUID. A spelling, table index,
   file position, checkout path or export route cannot substitute for it.
3. Resolve names through the current world's selected bindings. Keep that
   interpretation with the identity. Form a receiving view with the
   contributions the module actually selected. Importing another helper
   cannot mutate its source world or register a method globally. A UUID
   match alone grants neither visibility nor [layout compatibility](StoredGraphs.md).
4. Preserve the written use and canonical origin even on a failed argument.
   A [method report](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Modules.md#method-identities-in-error-reports)
   needs both namespaces and spellings and the full UUID of the family or
   definition identified. Keep this evidence available for runtime reports
   tied to a named use.

[Dedicated worlds](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/ModuleWorlds.md#module-world-inventory)
(H-240, H-245) can share immutable storage as long as observations stay
independent. Freeze the admitted inheritance relationships and carry
each disjoint constraint with its original exemptions into the selected view.
Merging worlds cannot grant a new exemption to an invalid descendant.
The [shared pool proposed in H-533](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/ModuleWorlds.md#type-carried-disjoint-constraints-and-endpoint-ancestry)
is optional. Adopt a physical sharing scheme only with evidence that it
preserves those checks and reduces a measured cost.

Use the [released Unicode profile](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Source.md#unicode-names-and-operator-characters)
on every plane. Find the longest identifier before classifying contextual
words. Keep the character data independent of the host locale. Both
[generated tables](../workloads/level-2/unicode-profile/) share a compact
page encoding. The seed has its [own copy](../seed/lang_character_data.hh).
The booter shares [non-ASCII predicates](../booter/library/pcl/Characters.cod)
with pcl and keeps a direct ASCII path. A profile update needs agreement
between both readers and the library on boundary characters.

## No module identity

**Do not assign identity to a module or introduce a concept of module
identity.** This prohibition applies throughout the seed, the booter
and the planned `e-wrks/cod` compiler, including module world formation.

Consider `rows[0] <- prior`. The array element is `Row` and the caller
binds `const ref prior = make Prior { value <- 41:UInt64 }` through a
renamed re-export of `Row`. Reading `rows[0].value` must give **41**,
just as it does with the constructor inline. A second
definition of `Row` with identical fields at the same source position in
another file must fail this copy. Dropping the module half of a pair
and comparing declaration positions alone would conflate the two types.

* A package has its package UUID. A [module world](https://github.com/e-wrks/cod-lang/blob/v0.8.3/docs/Glossary.md#module-world-and-tls-world)
  determines which bindings and interpretations are available. Resolve
  names there. Preserve the chosen view, permissions and diagnostic sites.
  A source path locates input. A visit row lets the compiler schedule
  initialization once. Neither supplies identity. Never turn a path,
  its hash or a visit index into a substitute module identifier.
* **Compare concrete nominal types by type UUID alone.** Give equality
  only the two opaque type identities. A compact reference is valid when
  it denotes the same canonical UUID record across all aliases in its
  table. Resolve it to the defining UUID before combining independent
  tables. Remove `identity_module`. Exclude module and site pairs, names,
  package qualifiers, availability and layout from this comparison. Keep the
  existing [member type and structural rules](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Modules.md#declaration-identities).
* Check the [indexed value transfer](#other-uses-of-selected-declarations)
  separately with the selected bits schema, a ready source and a writable
  destination. Derive [each operand's layout](BackingAndConstruction.md#inputs-to-layout-selection)
  solely from its concrete representation and storage conditions. A UUID
  match grants no access and supplies no [layout guarantee](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Modules.md#compatibility-checksums).

**At the definition.** Follow [CoD v0.8.3](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Modules.md#stable-uuid-derivation).
For a top-level type use `D(P, "type", filename, name)` directly. Take
the full package-relative filename from the original declaration.
Never allocate a UUID for the file, even as an intermediate. A relay
keeps the type UUID. The package UUID stays stable across this change.
Rebuild dependent interfaces. Use a compatible reader or migrate
persisted data carrying [earlier keys](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Modules.md#stable-uuid-derivation).

**Bootstrap coverage.** The [seed](../seed/lang_declarations.hh) and
[booter](../booter/cod/graph/RegisterDefinitions.cod) frame the defining
filename directly. Both retain the original family when a second source
contributes a method. The [Parcel replay](../workloads/level-2/declaration-identities/stable.py)
observes those frames and the catalog inputs. Retain
[ff329f2](https://github.com/e-wrks/cod-seed/tree/ff329f21e454b4fde1fb805e9619a71bcefd68d1)
as the earlier key scheme.

Loose declarations keep graph-local handles. The seed interns the role
and occurrence within each input and assigns a fresh declaration number.
The booter indexes the [declaration rows](../booter/cod/graph/DefinitionIds.cod)
by a sorted run and uses the original row ordinal with its role. A family
and a method introduced together still have distinct handles. Internal
member handles have no portable encoding.

For [named indexed copies](../workloads/level-2/declaration-identities/rows.py)
the operand check projects the type UUID of each checked place before
comparing them. The lexical member workspace needs a snapshot because it
cannot store loans into the graph owner's arrays. Copy the runs and the
used prefix after registering the declarations and their methods. Later
visits append rows and cannot change this snapshot. The copy costs the
sum of the prefix lengths across visits. The seed uses its existing
nominal records for aggregate bits transfer.

Other consumers still carry lookup coordinates into semantic checks.
Migrate them with their producers. Neither this change nor the portable
method subset covers every generic application or structural signature.

## No cross-module semantics

**Adopted for the seed, the booter and the planned `e-wrks/cod` compiler.**
Only the code forming a module world may distinguish imported and local
declarations. Check every use in its module world. The types available
to semantic checks, execution preparation, lowering and code generation
must make declaration origin unobservable. This applies to declarations
and bodies, including generic instantiations.

Consider a caller that selects the same function twice. `Types.cod`
exports the sum `Source` and a function `read` that borrows a readonly
`Source` and returns the site of a `Slot`. `Relay.cod` selects `read`
with `using` and re-exports it unchanged.

```cod
using "./Types.cod" Source { Slot, Blank };
using "./Types.cod" read;
using "./Relay.cod" read as relay;
```

`read(make Slot { site <- 41:UInt64 })` must give **41**. Replacing
`read` with `relay` must preserve that result. Both names designate one
definition with the same interpretation and permissions. The call
checker needs the readonly formal and the selected sum.

* **Form the module world.** Apply lexical scope, shadowing,
  [selection permissions](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Modules.md#public-selectors)
  and the ordered contributions to the [receiving view](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Modules.md#a-type-in-the-receiving-module-world).
  Preserve [declaration identity](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Modules.md#declaration-identities)
  through aliases and re-exports. Give every visible binding the same
  interface to its declaration, interpretation and effective permissions.
* **Check the use.** Pass only the facts the operation needs. Use opaque
  identities for equality and the selected view for lookup. Keep the
  [declaration origin](#no-module-identity), import path and any
  local/imported tag out of these types. A raw table index with a reserved
  value for local definitions would leak the same distinction. Exclude access to
  the underlying tables and helpers that could recover it. Diagnostics
  use the site to recover [both spellings and the UUID](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Modules.md#method-identities-in-error-reports)
  separately. Keep native entry selection in execution preparation.
* **Prepare the fused world.** [Lower each checked operation](ExecutionPreparation.md#lowering-checked-operations)
  with its selected interpretation. Each body keeps the world in which
  its uses were resolved. Share equivalent results where their
  dependencies agree.
  The [two parcel prices](#what-a-shared-lookup-can-lose) must still be
  **130** and **100**. A shared UUID cannot erase a private conformance
  or make it visible to another caller.

Use the [existing semantic graph](SemanticGraph.md#what-a-command-may-change).
Narrow the inputs at each producer and consumer together and remove
the old route-dependent branches. Existing tables can stay behind that
interface. This requires neither a copy of every definition nor an
additional graph walk.

**Migration is open.** On [both ab0cf0e booters](https://github.com/e-wrks/cod-seed/blob/ab0cf0ea1a9881824ef1034938d7ba17de2dc873/booter/cod/semantics/NameResolution.cod#L8620-L8661)
declaration and provider checks rejected both fresh arguments at `Slot`.
Only the direct selection emitted and ran. Swapping aliases moved the
failure with the route. Naming the argument first worked for both.
The trusted seed translated both fresh forms. The booter now uses
the [selected reader's signature](../workloads/level-2/sum-arguments/README.md)
for this argument and shares the constructor check with
[nested fields](BackingAndConstruction.md#nested-construction).
The aggregate writer retains its separate destination proof. The
remaining consumers below still need migration.

### Inputs to semantic checks

#### Selecting an enum domain

In `Types.cod`, a procedure branches on a borrowed [CoD v0.8.2 enum](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Source.md#typed-enum-domains).

```cod
default UInt64
using symbol "std:io" @print
export enum Tone:UInt8 { Quiet = 1, Soft = Quiet, Loud = 2 }
export proc before() -> void {
    const ref t = Quiet:Tone
    val n <- case t of { Soft -> 41 Loud -> 59 }
    behave @print(n)
}
```

Repeat the body in a client selecting `Tone {..}` directly or through
a re-export, with the same numeric default and output symbol. Both
procedures must print **41**.

**Give [operand checking](ScalarValues.md#checking-enum-cases) one
domain selected by the subject's nominal type.** A re-export preserves
that identity. A second declaration with identical names, backing and
codes has its own domain. Selecting just the type still supplies its
complete member table for patterns and coverage. Ordinary expression
lookup retains its own visibility rules.

Reuse the [enum header and member rows](../booter/cod/semantics/DeclarationTypes.cod)
already prepared for the module world. When a case needs them early,
stage them once through the existing type interface path. Keep the
usual publication point. The module world pairs the rows with their
spelling storage. Its lookup supplies the opaque type identity, integer
backing, distinct value count and canonical code for each member spelling.
Keep row locations, spelling storage and declaration origin out of the
types consumed by matching and coverage. A subject whose type becomes
known later uses the same lookup.

**Baseline at [c74b57f](https://github.com/e-wrks/cod-seed/blob/c74b57fcb2047cc5fd0b3a9b357e638bac75a2e9/booter/cod/semantics/OperandChecking.cod#L21638-L21644).**
Both booters refused the second borrowed case with either selection.
Grouping just that subject as `(t)` gave **41 41** by reading a value.
The trusted seed gave **41 41** with either spelling. The
[live guard example](ScalarValues.md#checking-enum-cases) shows why
grouping cannot repair a borrowed case.

#### Selecting a view component

In `Types.cod`, deliver the components of a [CoD v0.8.3 lexical record](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#lexical-records)
in reverse declaration order.

```cod
export view Cursor { val marker:UInt8, val offset:UInt64 }
export func cursor(n:UInt64) -> Cursor {
    return { n -> offset, 7:UInt8 -> marker }
}
```

In the entry, select `cursor` and `Cursor` and call this reader on
two fresh results, initialized with 17 and 41 respectively.

```cod
func read(view it:const Cursor) -> UInt64 { return it.offset }
```

Expect **17 41** beside the declaration, through direct selection
and through a renamed re-export. The [result labels](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/ResultsAndCleanup.md#lexical-record-results)
identify the slots. Reading `it.marker` must give **7 7**. A distinct
same-shaped `Cursor` still fails the formal's nominal type check.

**Use one operand check for view components.** The seed uses the
same facts for trusted translation. The booter and the planned
production compiler enforce the contract.

* Prepare the existing view shape even when its defining file contains
  declarations alone. Use the ordinary operand demand for an exported
  view. An unrelated function body must have no effect on field access.
* Resolve the label once on the receiver's concrete type. Locate the
  component rows after the shape's actual parameter count. Supply the mode,
  substituted type and scalar backing, access and [slot layout](BackingAndConstruction.md#inputs-to-layout-selection)
  through an input type that hides declaration origin. Report an unknown
  label at the use. Keep any calling convention for two borrowed owners
  out of general component lookup.
* Follow the [owner requirements of the component](OwnerRelativeReferences.md#owners-of-view-components).
  Preserve the checked slot offset for reads and updates. Lowering uses
  that offset directly. Keep the binding evidence needed for rebinding.
  Reuse the existing operand facts and layout preparation.

**Baseline at [1607ce4](https://github.com/e-wrks/cod-seed/blob/1607ce4621d2a6deab016741716169347a47c99d/booter/cod/semantics/OperandChecking.cod#L40797-L40803).**
Both booters sent the selected type to a [two-owner reference check](https://github.com/e-wrks/cod-seed/blob/1607ce4621d2a6deab016741716169347a47c99d/booter/cod/semantics/NativeDeclarations.cod#L8208-L8240)
and refused `it.offset` even with the marker removed. The seed and
the reader beside the type gave **17 41**. A constant reader gave
**71 71** in all three drivers with the same factory and calls.

**Bootstrap coverage.** The [component callers](../workloads/level-2/booter-cli/view-components.py)
exercise a one-word scalar slot on the live receiver, including a
branded offset, reversed labels and an update visible to the next
reader. Declaration-only providers supply the same checked shape.
The [split reader](../workloads/level-3/reader-adapters/trials/split.sh)
checks actual owners and movement for the existing two-role loans.
[Explicit annotations and factory results](#resolving-a-view-annotation)
remain separate limits.

#### Resolving a view annotation

Use the [same `Cursor`, factory and reader](#selecting-a-view-component).
The caller receives one fresh result directly and one through a wrapper.

```cod
func relay(n:UInt64) -> Cursor { return cursor(n) }
proc demo() -> void {
    view one:Cursor := cursor(17:UInt64)
    view two := relay(41:UInt64)
    behave @print(read(one))
    behave @print(read(two))
}
demo();
```

Expect **17 41**. Select `Cursor` through a re-export as `Position`
and use that name in the reader, wrapper and binding. The result must
stay the same. Selecting a separately declared `Cursor` with identical
components while keeping the original factory must fail.

**Resolve the view type once at each written use.** Apply the existing
view formal lookup to concrete annotations on bindings and callable
results. Preserve the rules for view parameters. Give signature checking,
operand demand and [result reception](Results.md#delivering-a-fresh-view-result)
the resolved type and its checked shape. Keep declaration origin outside
these inputs. A label denotes a component of that shape even when the
callable and the type are defined in different files.

Establish the producer's result independently. Under
[CoD v0.8.3 named reception](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#lexical-records)
the optional annotation checks that result. It cannot choose an overload
or supply a missing result type. Preserve the complete substitution.
Compare concrete nominal types by [type UUID](#no-module-identity) alone
and check actual owner bindings separately. Resolve the initializer
with the new name out of scope. Evaluate the producer once.

**Baseline at [1607ce4](https://github.com/e-wrks/cod-seed/commit/1607ce4621d2a6deab016741716169347a47c99d).**
The seed ran the example in all three arrangements. Even with the
wrapper and field reads removed, both booters rejected a selected
`Cursor` at the [binding annotation](https://github.com/e-wrks/cod-seed/blob/1607ce4621d2a6deab016741716169347a47c99d/booter/cod/semantics/NameResolution.cod#L5779-L5788).
Defining the factory beside the caller exposed a second gate at the
[return labels](https://github.com/e-wrks/cod-seed/blob/1607ce4621d2a6deab016741716169347a47c99d/booter/cod/semantics/NameResolution.cod#L5796-L5812).
A body containing only a throw still failed at the [declared result](https://github.com/e-wrks/cod-seed/blob/1607ce4621d2a6deab016741716169347a47c99d/booter/cod/semantics/OperandChecking.cod#L3533-L3549).
Check that signature even for an unused producer.

#### Declared owner positions in a view

In the [parser reader](../workloads/level-3/reader-adapters/trials/split.sh),
place the input bytes in the parsing region with the session and issue.
A reader using `Input[P,P]` must advance the offset to **1**. The two
declared positions share one actual owner. Declare `Input[owner P]`
and put all three components in P. Expect the same advance.

**Resolve zero, one and two owner parameters through the same path.**
Apply [CoD v0.8.3 owner roles](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#lexical-records)
in trusted seed translation and in the booter and planned production
compiler. Apply the [view annotation check](#resolving-a-view-annotation)
to each of these independent examples.

| Declaration | Use | Required correspondence |
| --- | --- | --- |
| `view Cursor` | `Cursor` | No owner argument. |
| `view Cursor[owner O]` | `Cursor[P]` | Every loan in O uses the owner supplied for P. |
| `view Cursor[owner L, owner R]` | `Cursor[P,P]` | Keep both positions and require the same actual owner. |
| The same two-parameter declaration | `Cursor[S,P]` | Bind independently. The actual owners may coincide. |

During world formation retain each parameter's kind, declaration
position and evidence of writable targets for that role. Use the
ordinary name resolver to check argument count and resolve each
argument by kind. In `Cursor[C, owner O]` the sole owner occupies
position two. Reuse the [existing shape and component rows](../booter/cod/graph/ModuleExportStorage.cod)
for operand checks. Compare nominal types by [type UUID](#no-module-identity)
and check the substitution separately. Start component lookup after all
declared parameters.
Pass only declared positions to [actual owner binding](OwnerRelativeReferences.md#binding-actual-owners-of-a-view).
An absent position must be impossible to query. A missing binding for
a required position is an error.

At [f0cb345](https://github.com/e-wrks/cod-seed/blob/f0cb345b85e574c2d1995defdcb9eedca8c80cbb/booter/cod/semantics/NameResolution.cod#L10254-L10301)
the early summary discarded a single role. Its writable flag for the
last parameter also assumed position two. Both booters ran the single-role
parser beside its declaration but refused the exported factory. Even an
empty reader could fail at the [selected type use](https://github.com/e-wrks/cod-seed/blob/f0cb345b85e574c2d1995defdcb9eedca8c80cbb/booter/cod/semantics/NameResolution.cod#L2278-L2304).
Retain the same parameter evidence through renaming and re-export.

**Bootstrap coverage.** The [view result callers](../workloads/level-2/booter-cli/view-results.py)
exercise explicit reception, labelled delivery and fresh forwarding,
including a factory in a third file. The public shape supports zero,
one or two owner positions. A readonly factory can deliver a view
without a writable owner. The supplier of the sole loan can be the
second formal even when its argument is written first. The [split
parser](../workloads/level-3/reader-adapters/trials/split.sh) tests one
declared position, a repeated owner and two independent owners.

The trusted seed covers scalar views and a borrowed string wrapper.
Its translation limit on the recursive Tree loans remains. Keep the
[empty aggregate plan](ExecutionPreparation.md#view-fields-with-an-empty-aggregate-plan)
separate from checking the result and its owners.

#### Other uses of selected declarations

Apply the same boundary to every consumer, including brand backing,
exception fields, sum patterns, cap ancestry and generic array layout.

| Use | Facts the checker needs |
| --- | --- |
| Indexed value transfer `rows[0] <- prior` | Nominal element identity, [bits classification](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Storage.md#bits-payloads) and layout, a ready source and a writable destination. Check bounds before evaluating the source and retain the destination owner and position. |
| Implementing [knowhow](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Modules.md#selecting-knowhow-implementations) `Bounds[Parcel]` | The selected head, all required operations and permission to implement them. World formation interprets `import` and `using`. The checker requires the grant and checks both `low` and `high`. |

**Remaining limits at ab0cf0e.** Both booters refused the
[named row write](https://github.com/e-wrks/cod-seed/blob/ab0cf0ea1a9881824ef1034938d7ba17de2dc873/booter/cod/semantics/OperandChecking.cod#L26323-L26349)
and [value component read](https://github.com/e-wrks/cod-seed/blob/ab0cf0ea1a9881824ef1034938d7ba17de2dc873/booter/cod/semantics/OperandChecking.cod#L40559-L40564)
when the types were selected. The seed refused the [two-operation implementation](https://github.com/e-wrks/cod-seed/blob/ab0cf0ea1a9881824ef1034938d7ba17de2dc873/seed/lang_declarations.hh#L2572-L2583)
even with the grant. Both booters accepted it and correctly rejected
the same block with only `using`.

## What a shared lookup can lose

In [Published](../workloads/level-2/type-qualified/public/parcel/local/Published.cod),
the client selects `policy` from the [adapter](../workloads/level-2/type-qualified/public/parcel/local/Private.cod)
and `Parcel` from Shipment. Inside `policy`, the adapter's private
`Handling` conformance raises the minimum to 130. The client's own
`Parcel::minimum()` still gives 100. Both calls use the same type UUID.

Caching one minimum method under that UUID would let whichever call the
compiler checked first decide both prices. This is the
[global registration anti-pattern](https://github.com/e-wrks/cod-lang/blob/98eb71d6051c69c68f7037bd344d4540ea48d3a3/design/ModuleWorlds.md#global-registration-anti-pattern).
Reuse a selection only where the relevant interpretation agrees. Trace
which binding grants each use and which contributions it brings into
that world. If both methods quoted 100, observing the prices could miss
the same leak of a private conformance.

Order matters independently of visibility. The reviewed
[default selection](https://github.com/e-wrks/cod-seed/blob/48f70d4f9147eb5d25415a9f867e399f360322ec/booter/cod/semantics/QualifiedImports.cod#L108-L154) gathered parent and additional relations
separately. The [receiver view](https://github.com/e-wrks/cod-seed/blob/48f70d4f9147eb5d25415a9f867e399f360322ec/booter/cod/graph/NamedRecordViews.cod#L132-L183) sorted handles for storage.
The [two client orders](https://github.com/e-wrks/cod-seed/tree/48f70d4f9147eb5d25415a9f867e399f360322ec/workloads/level-2/type-qualified/public/parcel) both reached ambiguity at the first
call with either import spelling. Preserve the order in which selections
contribute to a list even if the lookup index uses a different order.

## Startup has its own dependencies

Populate static namespaces before running initializers. For a
[declaration-only cycle](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/ModuleWorlds.md#declaration-only-cycles)
(H-492), make independently available interfaces visible together.
A global can have a known identity while its value is still unreadable.
Track readiness through actual uses, including calls made by initializers.

Incorporate each module once. Retain module scopes through process exit
while restoring active lookup when initialization returns. See
[H-140 and H-166](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/SymbolicDynamicScope.md#complex-composition-and-initial-lowering).

Provide host facilities, then select eligible entry procedure defaults
against fresh default TLS. Capture the required incoming bindings at that
point. An unavailable capture leaves the previous binding in place. Later
installation cannot retroactively select the family.

Schedule ready dependency prefixes and `postpon` blocks, including entry
blocks. Keep each dependency prefix before its own blocks and preserve
block order within a module. Other ready work may intervene. Run the
entry's ordinary body only after successful initialization. Drain registered
module defers on normal shutdown in reverse registration order across
modules. A depth-first import walk alone cannot express all these orders.

## Implementation and limits

* Follow [seed module selection](../seed/lang_modules.hh) and
  [definition IDs](../seed/lang_declaration_ids.hh) alongside the booter's
  [lexer](../booter/cod/syntax/Lexer.cod), [stable keys](../booter/cod/graph/StableKeys.cod),
  [exports](../booter/cod/graph/ModuleExports.cod) and
  [readiness checks](../booter/cod/object/InitializationReadiness.cod).
  Bootstrap uses manually staged [package roots](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Modules.md#project-roots-and-entry-files).
* The [identity replay](../workloads/level-2/declaration-identities/) covers
  shared and independent comparisons, changed spellings and selected error
  paths. See also [receiver interpretation](https://github.com/e-wrks/cod-seed/commit/b4d6090e4d1ec9d25a45b60d882c12295eb138d9),
  [Unicode inputs](../workloads/level-2/unicode-profile/) and
  [entry blocks](../booter/docs/CompilerPipeline.md#entry-module-postpon-blocks).
  These examples leave arbitrary separately built interfaces, general
  operator vocabularies and arbitrary cyclic initialization to verify
  independently.
