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

### Inputs to layout selection

**Only the concrete representation after substitution and the actual
storage conditions may determine layout.** Enforce this in the input
types of the seed, the booter and the planned `e-wrks/cod` compiler.

In [`rows[0] <- prior`](ModuleWorlds.md#no-module-identity), select
`Row` directly, rename it or reach it through a relay. Let one caller
also see a method on `Row`. With the same storage conditions all three
must use the same field offsets, widths, alignment and array stride.
For the builtin bits transfer, each must read **41** from the first row.

* Resolve [availability and interpretation](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Modules.md#a-type-in-the-receiving-module-world)
  before selecting an operation. Check permissions and [bits eligibility](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#bits-payloads)
  independently. A visible method may change which operation runs.
  It cannot change how a field is stored.
* Project the existing checked schema to its representation facts,
  including ordered fields, storage modes and variant definitions.
  Combine them with the target ABI, placement and relevant widths
  supplied by the actual owner. Exclude module information, selection
  routes, visible methods and conformances from the selector's inputs. Give
  it no table, callback or enclosing context that could recover them.
* Use the resulting layout for each operand at its actual placement.
  Preserve it with the [owner and position](OwnerRelativeReferences.md#layout-belongs-to-the-selected-target).
  Keep [index checking](ArrayIteration.md#index-types-and-element-representation)
  separate. Reuse the existing layout calculations and copy plan.

**A type UUID alone cannot select a layout.** In
[ParcelLayout](../workloads/level-2/declaration-identities/ParcelLayout.cod),
the stored edge from `Desk` to `Parcel` follows the graph's 32- or
64-bit format. The two `UInt64` fields in `Parcel` retain their widths.
Across builds, exchanging mass and volume preserves the type UUID and
size. The [layout check](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Regions.md#layout-checksums)
must still reject the incompatible file. In the [Parcel replay](../workloads/level-2/declaration-identities/layout.py)
the matching reader gives **12** and the type assertion handler gives
**92** for swapped fields. The seed and both booters reproduced these
results at both regional widths at `ff329f2` under the earlier key rules.
Keep [identity and layout checks separate](StoredGraphs.md#prepare-the-evidence-on-both-sides)
when migrating the keys.

The [indexed copy](../booter/cod/object/AggregateObjectPlan.cod) takes
the completed extent, packed stride or C byte stride into
`record_array_index`. A named source uses its checked access and actual
owner. A saved element keeps the original selection across growth. The
[replay](../workloads/level-2/declaration-identities/rows.py) checks the
two coordinates independently and the unchanged neighboring row.

**Migration remains open.** At `ff329f2` the [seed](https://github.com/e-wrks/cod-seed/blob/ff329f21e454b4fde1fb805e9619a71bcefd68d1/seed/lang_llvm.hh#L545-L566)
reads the schema through the whole program. The booter's
[extent lookup](https://github.com/e-wrks/cod-seed/blob/ff329f21e454b4fde1fb805e9619a71bcefd68d1/booter/cod/object/AggregateObjectPlan.cod#L228-L251)
and [copy plan](https://github.com/e-wrks/cod-seed/blob/ff329f21e454b4fde1fb805e9619a71bcefd68d1/booter/cod/object/AggregateObjectPlan.cod#L383-L391)
still inspect origin. Narrow those inputs at the existing lookups.

### Owner format and allocation authority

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

## Nested construction

The [scoped planner](CallEntry.md#capturing-a-nullable-binding) writes a
sum alternative with another alternative in its payload.

```cod
(captures[count].source <- make SupplierOwner {
    storage <- make CapturedRegionController { owner_site <- owner_site }
}):void
```

For [CoD v0.8.0 make by init](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Storage.md#nominal-declarations-and-construction),
resolve each written constructor in its scope. Then check that
`CapturedRegionController` belongs to `HereOwnerStorage`, the declared
type of `storage`. An alternative of another sum fails this check even
if it has an identical `owner_site` field.

**Resolve nested initializers through the ordinary field path.** Keep the
outer destination decision separate from lookup inside its fields.
In [name resolution](../booter/cod/semantics/NameResolution.cod), preserve
the outer `inline_sum_initializer` decision. Once an alternative binds,
use `resolve_record_initializer` with inline fields enabled. For each
builtin field transfer, give its input the field context and restore
the previous context afterwards. Apply the same
rule through intervening products. Preserve visibility, shadowing,
placement checks, field rebinding and user-defined transfers.

[Field preparation](../booter/cod/semantics/CaseSchemas.cod) passes the
declared field type to `prepare_bits_construction`. Check the selected
declaration against the schema in the
[selected view](ModuleWorlds.md#no-cross-module-semantics), then reuse
[operand checking](../booter/cod/semantics/OperandChecking.cod) for the
field inputs. Lower the checked selections directly. This needs no
second name search, extra traversal or compiler-generated binding.

Use that same constructor check for a direct argument and for a
[bits transfer](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Storage.md#payload-transfer-and-place-selection)
through an existing `ref`. The caller lends the fresh sum to the
[reader](ModuleWorlds.md#no-cross-module-semantics) for the call. For
`a <- make Slot { site <- 41:UInt64 }`, check the current writable
target of `a` and prepare `BitsPlaceTransfer` as for a writable formal.
Keep the binding. An earlier reference to that target must also read
41. Rebinding `a` with `=` would leave the earlier reference on the
old value. Preserve the selected transfer method when one applies.

**Coverage and delivery.** At [823394b](https://github.com/e-wrks/cod-seed/blob/823394b4a2d6962c5428c3bf12750b699e362010/booter/cod/object/ScopedObjectPlan.cod#L137-L146)
the booter reused the outer flag and skipped constructor lookup for
`CapturedRegionController`. On [both booters at 0fce719](https://github.com/e-wrks/cod-seed/tree/0fce7196e962dba6cd028c9f9ae96ae70a1b3fcb)
the same failure affected writes to a formal, indexed elements and
fields of indexed rows. Importing both sums worked. The [trusted seed](../seed/lang_seed_bodies.hh)
already translates the direct form.

The [scoped planner](../booter/cod/object/ScopedObjectPlan.cod) now
writes both owner alternatives directly. The [three-file caller](../workloads/level-2/sum-arguments/README.md)
leaves the first slot at 17, adds 40 to the controller site of 1 and
reads the owner word site of 59. Both direct and named inputs must
give `17 41 59`. The [field checks](../booter/cod/semantics/CaseSchemas.cod)
retain the nominal type, so changing the payload to an unrelated sum
with identical fields still fails.

For a direct call, bind the written alternative with ordinary shadowing.
Use the [selected signature](ModuleWorlds.md#no-cross-module-semantics)
to check the expected type. Before lending the fresh bits,
[operand checking](../booter/cod/semantics/OperandChecking.cod) requires
the construction for this argument, the caller's lexical scope, a
readonly loan, matching nominal identity and a result that can leave
the loan behind. Retain the call's owner binding and completion checks.
An aggregate writer has separate output and index requirements. Three
owners alone establish neither a writer nor a writable second argument.

For a [local sum write](../workloads/level-2/sum-arguments/README.md#writing-through-a-local-reference),
use the declaration's `LexicalSumReference` and `BitsConstruction` to
recover the nominal type. Keep the destination expression in the
transfer plan. Check its access and presence at the write. A fixed
binding can still select a writable target. A named input must pass
the same nominal and presence checks as a field input.

[Replacement](../booter/cod/object/ModuleLowering.cod) selects the
destination before evaluating the input, takes a snapshot of a borrowed
source and copies the active alternative on success. If the input rebinds
`a`, the transfer result still selects the earlier target. A subsequent
read of `a` sees the new one. The tagged lexical constructions here use
fixed words. A [managed target](OwnerRelativeReferences.md#sources-of-managed-offsets)
requires its own proved position through evaluation.

The booter still limits binding a second local reference directly to
the first sum. Repeated construction, explicit placement, argument
remapping and nonempty array fills retain their own admission checks.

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

## Preserve the reservation through initialization

The initializer of `x` grows its own region. Reading `x` must print **41**
even if the backing moves between reservation and the first store.

```cod
default UInt64
using symbol "std:io" @print
array Growth[UInt64]:UInt8
region Store {}

proc demo() -> void {
    own region g:Store <- make region(32 -> ptr_bits) {}
    const ref x = make UInt64 in g {
        {
            const ref pad = make Growth(1048576:UInt64, 7:UInt8) in g
            assert pad[1048575:UInt64] == 7:UInt8;
            41:UInt64
        }
    }
    behave @print(x)
}
demo();
```

**Adopted for every managed allocation and initializer in the seed,
booter and planned `e-wrks/cod` compiler.** Follow CoD v0.8.3
[construction](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#nominal-declarations-and-construction)
and [relocation and publication](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#relocation-and-publication).

1. A successful reservation or checked reuse claim establishes the
   [target locator](OwnerRelativeReferences.md#receiving-a-reserved-target).
   Keep the actual owner, original byte offset, extent and checked
   [layout](#inputs-to-layout-selection). On a hit use the fitted
   offset. On a miss use the new reservation's offset. For an array
   retain the header position, stride and actual count, including any
   adjustment made by the fit. Preserve the required order of size
   checks, reservation, operand evaluation and fill preparation.
2. Pass that locator to the initializer. Keep it across calls, growth and
   [cleanup](Cleanup.md). Resolve against the current backing **inside
   each read or write**. Inline fields use the checked displacement
   from the enclosing position. A separately allocated child has its
   own position. Encode that position when installing its edge.
3. Deliver the original selection to the reference receiver only on
   successful completion. Keep the existing initialization checks.
   Reservation alone gives no permission to read. On failure preserve
   earlier effects and run the required cleanup. Skip publication and
   leave the failed rebind uncommitted.

**Evidence and remaining work.** At [b2b40b4](https://github.com/e-wrks/cod-seed/commit/b2b40b43fe3b6680f4d77e396a59588392216039)
the seed-generated program above terminated with signal 11 after one
observed move at both regional widths. The [scalar path](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_llvm.hh#L8584-L8593)
passed the old address to the [store](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_llvm.hh#L8895-L8906). The first
booter printed 41. Both printed 41 with an array of length 2 and last index 1,
or with growth before construction. Both booters also lost a writable
byte's old target when rebinding failed after growth. A retained
`UInt64` with a `claim_fixed` method could fail even without movement.
The reader interpreted the saved address as an offset.
When rebinding a reference initially selecting 17, force an assertion
failure after growth or a capacity failure reserving the array. Printing 91
in the handler and then reading the binding must give **91 17**.

**Regional scalar coverage.** The [seed](../seed/lang_llvm.hh) carries
the selected `TargetLocator` through initialization. Only proved direct
storage can supply a `DirectPlace`. The [booter](../booter/cod/object/ModuleLowering.cod)
uses `ScalarReceipt` for a checked local reference or a retained claim
result. It resolves a temporary for the store and delivers the joined
position. The manager's access convention remains independent of the
constructed target. The [binding check](../booter/cod/semantics/OperandChecking.cod)
keeps the actual owner and physical scalar width for writable locals
and allocations through an owner parameter.
[Reservation and claim controls](../workloads/level-2/loan-forwarding/README.md#regional-scalar-reservations)
cover both store widths, cleanup, reuse and failure.

For [`make Growth(...)` and `make Rows(...)`](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/workloads/level-2/sum-arguments/selection.py#L19-L63), both drivers still emitted
a base subtraction even when the binding went unread. Check the source
of each saved position in generated code as well as the moved result.
Include [product fields](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_llvm.hh#L8948-L9019), [sum alternatives](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_llvm.hh#L8495-L8549),
[reference fills](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/booter/cod/object/ModuleLowering.cod#L8324-L8403),
[generic construction](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/booter/cod/object/ModuleLowering.cod#L11063-L11075) and [same-owner text copying](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/booter/shared/runtime/cod_lang_runtime.c#L1278-L1296).
The text helper also recovers the source position internally.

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
