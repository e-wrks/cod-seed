# Compiler storage across visits and growth

[Reader growth](../workloads/level-3/reader-growth/) exposed a failure
that a row count missed. A reader prepared a row, invoked a callback and
then appended the row. The callback could grow the backing. Thirteen rows
were announced but only six were reachable. Follow the links and compare
the input spans after resuming the reader.

[CoD v0.7.1 stored fields](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#stored-fields) ·
[Collection loans](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/libraries/Collections.md#detached-deque-items-and-vector-slot-loans) ·
[Indexed destinations](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/libraries/Collections.md#bounds-and-indexed-destinations)

## Pick an identity that survives the next operation

| Lifetime | What belongs there | How a later reader finds it |
| --- | --- | --- |
| Compilation | Module index, canonical paths, interned spellings and published interfaces | Graph-local IDs and the originating graph |
| Opened source revision | Immutable bytes with their matching line index | Original byte spans interpreted against this revision |
| Active visit | Syntax, local definitions, dependencies and workspaces | A node ID with the matching revision and an occupied index below the published count |
| Reporting destination | Diagnostics retained after the source or visit ends | Resolve locations while their revision is live and preserve the requesting edge |

Keep the booter's [source acquisition](../booter/cod/NativeSourceUse.cod)
independent of semantic policy. Parse and report against the same acquired
revision. Release temporary token storage after the syntax and dependency
records contain what later visits need. An ID from another compilation
can have the same numeric value. A [declaration UUID](ModuleWorlds.md)
has a different lifetime and purpose again.

Probe canonical bytes during the resolver's loan. An interned spelling
need not yet have a visit. Track discovery, active visits and completed
interfaces separately. Publish a checked interface only after its required
work succeeds. Across a child call retain the parent's frame, revision and
IDs. Reacquire table views before use. Report failed dependencies at their
requesting edges and continue independent checks. A diamond must not
incorporate or initialize a module twice.

## Publish initialized prefixes

The [StringTable](../booter/cod/StringTable.cod) interns exact UTF-8 bytes.
Use a hash to locate candidates and compare length and bytes to settle
collisions. Keep stable entry IDs when rebuilding buckets. Capacity admits
a destination. Only the published count admits a read. Prepare storage,
bytes, entry and index before exposing the new ID. A failed growth must
leave earlier IDs usable.

Keep [raw places](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/ConstructionAndAcquisition.md#raw-places-and-explicit-readiness-assertions)
raw through projections and aliases. A typed layout query or a known
array size gives no evidence of initialized elements. Where the library
asserts readiness after checking the published prefix, preserve the same
target, owner and access. The author establishes readiness at the assertion.
A false assertion has undefined behavior. The compiler needs no hidden
readiness flag per slot.

Distinguish [backing movement](BackingAndConstruction.md) from replacement
of a vector's element storage. A loan of a live inline cell follows that
cell through a base move and sees writes to it. Replacing its storage or
repurposing the cell ends that loan. Save an independent value for a
historical observation or use an ID to look up the current element again.
Following a reference element can instead lend a separately live object.
A deque detaches an item from its link so that the link can be recycled
while the item remains borrowed.

Use the logical index domain for builtin bounds checks. An invalid
destination raises the default bounds error before any right-hand effect.
Keep an indexed read, indexed value transfer and indexed reference binding
distinct in the syntax and selected family. Ordinary indexing tries fixed
methods across the eligible families before variadic methods. Within each
group try concrete receiver methods, abstract defaults and free operators
in order. [Named dotted calls](ExecutionPreparation.md) have their own order.

## Implementation and limits

The [module index](../booter/cod/graph/ModuleIndex.cod),
[visit policy](../booter/docs/ModuleGraph.md#module-index-and-visit-policy)
and [syntax storage](../booter/cod/syntax/ParserStorage.cod) describe the
booter's representation. The [seed](../seed/lang_modules.hh) may retain
its own C++ tables. It must translate the same CoD accesses through
growth. Compare [vector growth](../workloads/level-2/vector-public-growth.cod),
[deque reuse](../workloads/level-2/deque-link-reuse.cod) and
[element loans](../workloads/level-2/array-element-loan/). Check the
[width limits](OwnerRelativeReferences.md#implementation-map) before
assuming that an accepted indexed read lends a live target.

Keep ordinary collection policy in the bundled library. Require the
[named nominal capability](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#named-library-capabilities)
for independent implementations, including builtin receivers. For example,
[a hash collection](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/libraries/Collections.md#selecting-key-operations)
needs both the selected hash member and equality evidence. The compiler's
internal string table gives no such public conformance by itself. Revisit
table representation when a real graph shows a capacity or lookup cost.
