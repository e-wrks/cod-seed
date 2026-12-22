# Backing, construction and storage reuse

[CheckFlat](../workloads/level-2/ordinary-construction/CheckFlat.cod)
constructs a tagged key. An assertion after the first write and a deferred
failure after both writes must each leave 41 in the caller. Effects of
argument evaluation remain. Seeing every field written is insufficient
evidence that construction succeeded.

[CoD v0.7.1 construction](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#nominal-declarations-and-construction) ·
[Graph movement](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#graph-edges-and-backing-movement) ·
[Region options](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#region-construction-options) ·
[Field policy](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/BuiltinModules.md#manager-selection-and-field-policy)

## One type, actual owner layout

Keep one nominal declaration across admitted lexical and regional
placements (H-478). Determine layout from the concrete member type and
the actual owner's format. Follow inline storage dependencies through
the parent, fields and active sum representation. A stored edge has a
known width without inlining its target. This permits a first-field
self-reference without recursive expansion of the layout.

Keep the prefix, root, aligned extents, array headers and strides in the
size calculation. Zero denotes a null stored link. Each addressable
target in the graph has a positive offset. A 32-bit graph can have an
exclusive end of 2³², so check the end before narrowing. The lexical width and each
region's independently selected width stay fixed for that owner's lifetime.
Exercise the width that changes the layout under review.

Use [shared owner resolution](OwnerRelativeReferences.md) for H-436 and
H-437. For [identity](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/RegionalAndLexicalStorageRefactor.md#reference-identity-and-the-is-operator)
(H-439–H-441), evaluate operands once left to right. Compare actual owners
and normalized target locators. Preserve distinctions between subobjects
even at equal byte addresses. A contextual null takes the other operand's
owner. Two explicitly qualified nulls in different owners compare unequal.

Keep [allocation authority](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#owner-qualified-construction)
with each checked role (H-438). In [Move](../workloads/level-2/loan-forwarding/Move.cod),
`output` supplies a writable target and `const owner A` forbids
construction through A. The caller grants `owner V` the authority
to grow the same region. Carry the resolution context through forwarding
without transferring V's grant to A. The callee needs to find the moved
word through A even if it cannot prove that A and V coincide.

## Growth, replacement and release

[Backing growth](BackingGrowth.md) follows the interrupted write through
the platform mapping operation and back into the caller. It separates
current Linux behavior from other host candidates and future tuning.

* Give each live full activation needing dynamic backing its own contiguous
  span. Materialize it at first need. Use a page-rounded initial allocation,
  then checked doubling to reach the required extent in one growth step.
  Keep the owner anchor outside the span. Recursive live activations cannot
  share the same storage.
* [Extend in place or remap](BackingGrowth.md#from-a-request-to-a-live-extent)
  the existing pages into the prefix of a larger span. Preserve offsets
  and alignment without copying payloads or fixing edges. Publish the new
  base only when the entire span is usable. Finish
  fallible preparation before invalidating the old view. On failure retain
  the prior backing, used extent and completed effects.
* Private built-in regions also preserve the owner across growth. A sizing
  hint is distinct from a hard logical limit. Account for the header and
  padding against that limit independently of OS page rounding. Distinguish
  a hard capacity refusal from ordinary backing exhaustion.
* [Explicit resize](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/RegionalAndLexicalStorageRefactor.md#entry-failure-and-returned-ownership)
  consumes the input at entry. A failure preparing arguments leaves the
  existing obligation with its holder, subject to earlier operand effects.
  After entry the callee cleans up even on failure. Deliver one replacement
  only after successful cleanup. Pair releases with the actual allocator.
* Finish cleanup before ending the owner. The [bounded span cache](BackingGrowth.md#after-owner-cleanup)
  can then reuse a whole span with an empty allocation prefix for a new
  owner. Budget idle address reservations and retained pages separately.
  Prior references and initialization proofs expire. Cache tuning and
  host mapping choices need separate workload and host evidence.

## Checking a change of holder

After an ownership transfer the same region instance can remain live
under a different holder. After consuming replacement the old instance
has ended even if the new one has the same layout. A declaration in
an active lexical scope alone cannot prove that the old target is live.
Carry both holder availability and actual instance identity on normal
and exceptional edges. Check loop backedges and uses retained by a
callback, installation or deferred argument before retiring a holder.
The [exception handoff](Cleanup.md#keeping-the-original-exception-live)
is one consumer of that distinction.

## Initialization and live reuse

For [make by ctor](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#member-type-inference-in-make-by-ctor)
determine one concrete member type from written arguments, defaults and
constructor signatures before allocating. The receiving context cannot
break a tie. Reserve typed storage before evaluating constructor operands.
A reservation failure skips them. A reservation supplies identity and
extent, with no initialized read. Make by init uses its written initializer
directly. Initialize inherited storage on the same target and discharge
all required fields and [cleanup](Cleanup.md) before
publication. For H-601/H-602 an ordinary `init ref` owes the original
target. A declared `init ref var` or `init ptr var` owes the caller's slot.
A local rebind cannot discharge a duty on a different place. See also
[joint initialization](GraphTransfer.md).

A container binds its actual reuse manager at construction. Rebinding a
root affects new instances. The type selects eligible fields, the manager
owns its metadata and free extents, and allocation still requires authority.
Moving a free extent between managers in the same owner requires withdrawing
it first. Recycling a detached deque link cannot invalidate live item loans.

The [bootstrap manager](../booter/library/containers/Reuse.cod) groups whole
extents by byte length and guaranteed alignment in the same owner. Prefer an
exact alignment, then a sufficient stronger alignment of the same length.
Check typed fit, remove one extent or reserve fresh on a miss. Use the
complete array layout for an array claim. Splitting or coalescing extents
would need evidence of a real cost from this simpler policy.

Return a detached link to the list for its whole extent. After two pops,
keep both item loans alive. Two pushes can claim the two links once each.
A third must take the fresh path if those were the only free links.
This separates reuse of a link from reuse of the item it used to name.
Keep policy settings and inspection with each concrete manager. For a
manager that splits extents, measure the effect of a minimum remainder
on the caller's own allocation sequence before adding a tuning option.

## Implementation and limits

Follow [seed layouts](../seed/lang_nominal_layouts.hh) and
[span planning](../seed/lang_lexical_spans.hh), booter
[layouts](../booter/cod/object/ObjectRecordLayouts.cod) and
[span planning](../booter/cod/object/LexicalSpanPlan.cod), and the
[shared runtime](../booter/shared/runtime/cod_lang_runtime.c).
[Construction](../workloads/level-2/ordinary-construction/),
[manager rebinding](../workloads/level-2/reuse-multiple-roots.cod) and
[link reuse](../workloads/level-2/deque-link-reuse.cod) exercise different
obligations. [Seed lexical growth](https://github.com/e-wrks/cod-seed/commit/33243a002db0863006089068b74c51d6f9023764) covers selected Linux
scalar loans. See the [implementation map](OwnerRelativeReferences.md#implementation-map)
for other paths. Full span caching, all hosts and general consuming resize
remain separate coverage questions.
