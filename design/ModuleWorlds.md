# Source grouping, identities and module startup

[Freight](../workloads/level-2/declaration-identities/Freight.cod) explicitly
shares `ByWeight::cmp`. Reaching it through `FreightOrder::cmp` preserves its
family UUID. A separate volume comparison with the same short name must
stay distinct. If a helper already grouped an expression using that family,
importing the helper cannot give its operators new parentheses.

[CoD v0.7.1 fixity](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Source.md#user-defined-infix-fixity) ·
[Defining keys](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Modules.md#stable-uuid-derivation) ·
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
independent. Freeze the admitted inheritance relationships
and check imported disjoint constraints with their original exemptions.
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

## No cross-module semantics

**Adopted for the seed, the booter and the planned `e-wrks/cod` compiler.**
Every use is checked in one module world. There is no cross-module call,
construction, transfer or other semantic operation. The types available
to semantic checking must make it impossible to distinguish a local
declaration from an imported one.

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
  defining and publishing module IDs, import path and any local/imported
  tag out of these types. A raw table index with a reserved value for
  local definitions would leak the same distinction. Exclude access to
  the underlying tables and helpers that could recover it. Diagnostics
  use the site to recover [both spellings and the UUID](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Modules.md#method-identities-in-error-reports)
  separately. Keep native entry selection in execution preparation.
* **Prepare the fused world.** Retain each checked operation with its
  selected interpretation. Each body keeps the world in which its uses
  were resolved. Share equivalent results where their dependencies agree.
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
The trusted seed translated both fresh forms. Start with the reader's
signature and share the constructor check with [nested fields and
bits transfers](BackingAndConstruction.md#nested-construction). Apply
the same boundary to all remaining checks in both compilers.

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
