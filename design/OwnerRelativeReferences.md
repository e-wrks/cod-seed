# Owner-relative references

In [RebindInput](../workloads/level-2/loan-forwarding/regional.py), a procedure
updates the rank of a [row](../workloads/level-2/loan-forwarding/Move.cod).
The caller passes `row.rank` (17) as `output`, `row.first` (29) as `spare` and
`row.last` (73) as `last`.
The first two references share the owner role A.
The owner role V of `last` lets `grow` allocate in that region.

```cod
(output <- {
    output = spare
    grow(last)
}):void
assert output == 29:UInt64
```

**The write must reach `rank` and the next read must reach `first`.**
CoD v0.7.1 [selects the destination before the source](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Transfer.md#selecting-the-operation).
The source changes the binding of `output` and can move the backing before it
delivers 41. One owner context serves two different selections.

| Point in the call | Current target of `output` | Pending destination | What to observe |
| --- | --- | --- | --- |
| Select the left operand | rank | rank | Capture rank once. |
| Execute `output = spare` | first | rank | Only the binding changes. |
| Growth succeeds | first | rank | Resolve rank in the current backing and write 41. |
| Read `output` | first | None | Read 29. The caller sees rank at 41 and last at 73. |
| Growth fails instead | first before unwinding | Cancelled | No transfer occurs. The caller catches the failure and sees rank at 17. |

Saving the address of `rank` across growth can leave a stale address.
Reloading `output` after growth would write 41 to `first`. Either mistake
loses a selection the caller needs.

## Representation decision

**Adopted for the seed and booter.** See the [implementation map](#implementation-map)
for coverage and open work. The names below describe responsibilities.
Concrete type names, frame layouts and calling conventions can differ.

[H-436](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/RegionalAndLexicalStorageRefactor.md#locating-storage-and-interpreting-contents)
distinguishes the owner S of a binding slot from the owner O of its target.
[H-437](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/RegionalAndLexicalStorageRefactor.md#shared-owner-information-from-checked-declarations)
requires references proved to share an actual owner to share the information
needed to identify it and find its current backing.

| Responsibility | What the compiler must preserve |
| --- | --- |
| `OwnerBinding` | The checked association with an actual owner and the means to resolve targets there. Give [identity and storage access](#actual-owner-identity-and-storage-access) distinct typed projections of this binding. A caller can supply this context once for several parameters. |
| `ReferenceSlot` | The location of a binding in S with the checked owner binding for O and the physical layout needed to interpret its current selection. A slot can be rebound only as its contract allows. |
| `TargetLocator` | One selected target under O, independent of later changes to the source slot. Its type requires the [actual owner, relative offset and physical layout](#layout-belongs-to-the-selected-target) together. Preserve access, initialization and lifetime evidence for each view. |
| `ResolvedAddress` | A payload address usable only for the immediate read or write. It supplies [no target identity or offset](#no-address-to-offset-conversion). Resolve the locator against the current base at each access. |

Use `std::variant` in the C++ seed and sum types in the CoD booter to
express mutually exclusive alternatives. A managed locator cannot accept
a `ResolvedAddress` or omit the target layout. Restrict the
[sources of offsets](#sources-of-managed-offsets) by type. A rebind
requires a `ReferenceSlot`. Permission to rebind a formal alone does not
expose its slot to another caller. Apply the [capture decision](CallEntry.md#stored-selections-and-live-slots)
to both scoped handlers and synchronous `here` bodies. A source owner
number alone cannot establish that the receiving activation has the
means to resolve a target.

The following sketch shows the types crossing each operation in the
successful call. The brackets show owner associations. S owns the
formal slot and A owns the row. These facts can be implicit in generated code.

```text
saved = select(output)           → TargetLocator[A] for rank
rebind(output, select(spare))    → update ReferenceSlot[S, A] to first
grow(last)                       → 41, possibly with a new base for A
resolve(saved)                   → ResolvedAddress for the write of 41
resolve(select(output))          → ResolvedAddress for the read of 29
```

### What can be shared

Associate an ordinary `ref` or `ptr` with its target owner binding during
checking or trusted translation. Follow inferred owners, field projections,
formal substitutions, returns and captures. Reuse one runtime context for every
proven use of O that needs it. Each selection still has its own location.
In the example, sharing A leaves the saved rank locator independent of
the current contents of `output`. Allocation through V may move A's backing
even when the body has no proof that A and V coincide.

A successful [existential reception](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#receiving-and-testing-an-owner)
establishes a virtual owner once. Components under that binder share the
same actual owner. Two independent receptions with the same bound can
choose different owners. Recursive invocations can also bind the same formal
name to different owners. Share on proof of equality within its scope.
Equal spellings, bounds or base addresses alone supply no proof.

Preserve [slot and target permissions](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#binding-access-and-placement)
separately. Sharing a context grants no allocation authority, stronger access
or longer lifetime. A null `ptr` retains its owner and selects no target.

### Actual owner identity and storage access

The caller lends `a` from `demo`. The next invocation owns `b`.
Expect **91 91 17**. The two [owner names](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Source.md#symbolic-tokens-and-operations)
denote different actual owners. The [pending return](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/ResultsAndCleanup.md#inspecting-a-pending-return)
of `p` belongs to L, so the second test must agree with the first.

```cod
default UInt64
using symbol "std:io" @print
region Store {}
proc same(p:const UInt64 in L, q:const UInt64 in R) -> ref const UInt64 in L forall[const owner L, const owner R] {
    if (L is R) { behave @print(41:UInt64) } else { behave @print(91:UInt64) };
    defer { if returning (in R) { behave @print(41:UInt64) } else { behave @print(91:UInt64) } }
    return p
}
proc outer(a:const UInt64 in A) -> void forall[const owner A] {
    val b <- 19:UInt64
    const ref got = same(a,b)
    behave @print(got)
}
proc demo() -> void {
    val a <- 17:UInt64
    outer(a)
}
demo();
```

**Adopted for the seed, booter and planned production compiler.**
Give `OwnerBinding` two distinct typed projections. Only the checked
binding can supply them. An identity consumer cannot accept a controller
or a raw machine word. Preserve the distinction until emission.

| Consumer | Required input |
| --- | --- |
| Owner tests and return owner patterns | Actual identity of the live owner bound in this invocation. |
| Backing lookup, width selection and resolving a managed target | Storage controller for the proved placement. Interpret the saved offset with its physical layout at access. |
| [Capture and forwarding](ExecutionPreparation.md#capturing-and-forwarding-actual-owners) | The binding for each required role. Retain the live slot or saved selection when the operation also uses a target. |

Apply [proved owner relations](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/ResultsAndCleanup.md#receiving-and-testing-an-owner)
where they hold. An owner test or return owner pattern can otherwise
compare the actual identities supplied at entry. Different formal
positions can share one owner. Calling `same`
with two distinct cells in one activation gives **41 41 17**. Recursive
activations can bind the same role to different owners. Owner equality
alone establishes neither target equality nor additional access,
allocation authority or lifetime.

A proved regional binding can supply its controller word for both
purposes. For lexical storage preserve the supplying activation's anchor
across backing movement. A span controller, a descriptor address and a
missing controller cannot establish identity. Preserve the distinct
owners of [host arguments](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/BuiltinModules.md#host-modules)
and [image literals](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/libraries/String.md#immutable-text)
even when neither supplies an allocator. If the required identity cannot
be supplied, diagnose the use without publishing output.

**Evidence at [6c8cffd](https://github.com/e-wrks/cod-seed/commit/6c8cffd9e00a5a7ca128e8c5422f73649495ea55).**
Both booters gave **41 91 17**. The [owner test](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/booter/cod/object/ModuleLowering.cod#L13993-L13999)
compared two zero regional words. The [return observer](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/booter/cod/object/ModuleLowering.cod#L6783-L6828)
used each lexical anchor. The unused region isolates a separate
[empty plan lookup](ExecutionPreparation.md#optional-constructor-cases-and-aggregate-operations).
The seed stopped at the owner test. With that line removed all three gave
**91 17**.

### Reference identity and absent targets

Clearing a pointer must give the same selection as starting it empty
in the same owner.

```cod
val a <- 17:UInt64
ptr p:UInt64 in here = a;
(p = null):void;
ptr q:UInt64 = null in here
```

The tests `p is null`, `p is null in here`, `null in here is p`,
`p is p` and `p is q` must all be true. Under
[CoD v0.8.3 reference identity](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Source.md#symbolic-tokens-and-operations),
`is` and `is not` compare the actual owners and selected targets,
including absence. Clearing `p` preserves its owner and layout.

**Adopted for the seed, booter and planned production compiler.**
The [working specification](https://github.com/e-wrks/cod-lang/blob/main/spec/Source.md#reference-identity)
changes the admission rule. The booter must reject `p is q` and `p is not q`
without static proof of one actual owner. This includes an unknown
relationship, even if a particular call supplies one owner twice. An
[owner-name test](#actual-owner-identity-and-storage-access) remains
available. In `L is R && p is q` the right operand has the proof it needs.
The C++ seed translates admitted uses in trusted sources.

Use the same operand check for a pair and a null test. A bare null
takes its owner context from the other operand. An explicitly
qualified null keeps its owner. Reject two context-free nulls and
independent values without storage. For each side, supply any
[checked constructor case](ExecutionPreparation.md#optional-constructor-cases-and-aggregate-operations)
needed to recognize a stored product reference or a nullable stored
field. `NoConstructorCase` says only that this evidence is absent.
It establishes neither a null target nor permission to use the operand.
Keep the local and formal binding checks, access, reservation, owner
and presence rules.

* Require the same proof for typed or qualified nulls. For `p is not null in s`
  prove that p's owner is s even if p is empty.
  Grant a presence fact only when the test proves it for a stable
  selection in its own owner.
* In one owner, two absent selections compare equal. If only one
  is absent, the pair compares unequal. Interpret absence in each
  [storage representation](#how-to-interpret-a-location).
* Present selections in one owner compare equal exactly when they
  denote the same target, including the subobject. A record and its first
  field can start at the same byte. Equal payloads in distinct cells
  also give no identity evidence. Preserve layout for interpreting
  each selection. Access qualifiers alone cannot distinguish targets.

[Save each selection at operand completion](ExecutionPreparation.md#comparing-saved-reference-selections).
Apply `is not` by negating the result once.

**Coverage before [decision #160](https://github.com/e-wrks/cod-lang/issues/160).**
With the checked [4b2cc69 booter](https://github.com/e-wrks/cod-seed/commit/4b2cc69eb96580f0ef63fd087d84bec8eeec479d),
the guarded comparison returned true for one target and false for two
targets or two owners. Removing the guard still compiled. Comparing two
absent pointers from separate owners returned false. Both unguarded
cases now require static rejection. Keep the [v0.8.3 observations](../workloads/level-2/array-element-loan/README.md#comparing-scalar-reference-selections)
separate from evidence for the new rule.

At [f0cb345](https://github.com/e-wrks/cod-seed/blob/f0cb345b85e574c2d1995defdcb9eedca8c80cbb/booter/cod/semantics/OperandChecking.cod#L37557-L37602)
both booters indexed an empty table for `p is null` even in declaration
checking. Adding an unused region allowed emission and hosted execution
while declaration and C provider checks still failed. An unrelated
record formal hid the failure in all five commands because
[plan demand differs](https://github.com/e-wrks/cod-seed/blob/f0cb345b85e574c2d1995defdcb9eedca8c80cbb/booter/cod/graph/ModuleGraph.cod#L5360-L5383).

With that formal present, the [6c8cffd operand check](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/booter/cod/semantics/OperandChecking.cod#L37645-L37749)
accepted the first three tests but rejected `p is p` with code 1.
The scalar pair reached a check requiring a present product loan.
The trusted seed gave **true, false, false, true, false**. Its
[owner selection](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/seed/lang_llvm.hh#L2478-L2490)
compared a [lexical span controller](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/seed/lang_llvm.hh#L353-L364)
with the enclosing lexical owner. Starting both pointers empty hid
the discrepancy.

### Owners of view components

A [view formal](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#lexical-records)
borrows the caller's live slots. The [checked component mode](ModuleWorlds.md#selecting-a-view-component)
determines which owner evidence to use.

* For `val offset:UInt64`, the receiver supplies the slot and its
  lifetime. No additional owner argument is needed. Preserve a place
  until the use requests a value. Check write access on both the
  receiver and the component. With a writable formal, storing 59 through the
  first cursor must leave the caller reading **59 41** from the two
  cursors.
* For `ref` and `ptr`, the slot belongs to the record and the target
  belongs to the actual owner bound to the component's role. Use the
  existing [selection and layout](#layout-belongs-to-the-selected-target).
  Keep the slot offset distinct from a managed target's byte offset.
  An absent `ptr` retains the owner and layout. A readonly receiver
  also restricts writes through a derived loan. A fixed binding alone
  prevents [rebinding](#rebinding-permission-belongs-to-the-slot) and
  leaves the target's own access intact.

Keep this evidence through [word placement with an empty aggregate plan](ExecutionPreparation.md#view-fields-with-an-empty-aggregate-plan).
The [field emitter](../booter/cod/object/ModuleLowering.cod) uses the
checked word offset on the live receiver. For a borrowed tree it reads
the target and controller there. Only a proved inline operation can
share the receiver's placement with a product field.

At [1607ce4](https://github.com/e-wrks/cod-seed/blob/1607ce4621d2a6deab016741716169347a47c99d/booter/cod/graph/ModuleGraph.cod#L5546-L5562),
a view with a borrowed tree on either side of `val offset:UInt64`
exposed a second failure. With only declarations in the provider,
both booters rejected `it.after.atom` in declaration and C provider
checks while accepting emission. Adding an unrelated function
made both checks pass. Require the same component evidence before
[publishing the shape](https://github.com/e-wrks/cod-seed/blob/1607ce4621d2a6deab016741716169347a47c99d/booter/cod/graph/ModuleGraph.cod#L5947-L5950)
in each command.

### Binding actual owners of a view

The view declares O in its [first parameter position](ModuleWorlds.md#declared-owner-positions-in-a-view).
The factory supplies O through its second input, `b`.

```cod
view Cursor[owner O] { val offset:UInt64, const ref dest:Tree in O }
func cursor(a:const Tree in L, ref b:Tree in P) -> Cursor[P] forall[const owner L, owner P] {
    return { b -> dest, a.atom -> offset }
}
proc read(view it:Cursor[P], other:const Tree in P) -> void forall[owner P] {
    it.dest.atom <- it.offset
}
```

With `h.item.atom` equal to 17 and `g.other.atom` equal to 59 in distinct
regions, receive `view it := cursor(h.item, g.other)`. After
`read(it, g.item)`, expect **17** in `g.other.atom`. Reversing the sends
to `cursor(g.other -> b, h.item -> a)` preserves the result. Reject
`read(it, h.item)` even though the body never reads `other`. Both
[f0cb345 booters](https://github.com/e-wrks/cod-seed/commit/f0cb345b85e574c2d1995defdcb9eedca8c80cbb)
agree beside the declaration. The [published factory and reader checks](https://github.com/e-wrks/cod-seed/blob/f0cb345b85e574c2d1995defdcb9eedca8c80cbb/booter/cod/semantics/OperandChecking.cod#L18501-L18544)
still required two positions.

Reuse the selected signature's formal-to-actual correspondence for each
declared role. Evaluate arguments in written order. Check shared roles
when their inputs are ready. Carry the resulting bindings through
[fresh delivery and forwarding](Results.md#delivering-a-fresh-view-result).
Keep each [component selection](#owners-of-view-components), layout and
access independent even when the controller can be shared. Check the
writable path to the target separately from the caller's allocation
authority for that role. Preserve the existing calling convention.
A single role needs one binding and no additional runtime table.

### Rebinding permission belongs to the slot

In the [regional field caller](../workloads/level-2/array-element-loan/receipt.py),
change only `const ref field = rows[1].item` to `ref field = rows[1].item`.
Both select the same writable field. Either must see 59 written through
the array after growth and allow a write of 23 through `field`. Only the
second permits `field = rows[2].item`. A `ref field:const UInt32 in r`
allows rebinding but forbids the write. See CoD v0.7.3
[binding and target access](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Storage.md#binding-access-and-placement)
and [backing movement](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Regions.md#graph-edges-and-backing-movement).

**Adopted for the seed and booter.** Changing only permission to rebind
a `ref` or `ptr` must leave target placement and reference representation
unchanged. Enforce this at the compiler type boundary.

* Give placement and representation decisions only the checked target
  facts they need. Exclude the binding qualifier, the whole declaration
  and any lookup that can recover the qualifier. Both binding modes use
  the same `ReferenceSlot` view to select the current target. A present
  managed target produces a `TargetLocator` with its [actual owner,
  relative byte offset and layout](#layout-belongs-to-the-selected-target).
  Preserve explicit absence for a nullable slot.
* Check permission where an operation requests a rebindable destination.
  Only a proved destination can install a replacement. Reuse the
  [ordinary receipt path](Results.md#reference-initialization-and-rebinding)
  and preserve the slot's fixed target owner and layout contract.
  A saved selection keeps its own offset. Target access still governs
  every read and write.
* For an incoming word, require the supplying owner's checked storage
  convention. Two eight-byte layouts can share an extent. Use the
  controller selected on entry to resolve the position. Neither the
  width nor permission to rebind identifies the backing.

**Counterexample at [e579bac](https://github.com/e-wrks/cod-seed/commit/e579bac85bd229f08c0275d9cf7f4436ca829941).**
For `FieldUInt32In32` both booters gave **59 7 23 19 41** with the fixed
binding. Removing `const` left an address in the slot across a move.
Even without growth the word load included the tail byte 19 and the
store cleared it, giving **81604378683 7 23 0 41**. A single regional
`Cell` reproduced both faults. The seed preserved the target and width
in both binding modes.

**Local regional fields.** For [RegionalField](../workloads/level-2/array-element-loan/RegionalField.cod)
use the existing SavedIndexed position for the scalar field. Keep the
owner with the physical cell layout at the offset site. A name copy
takes the selected offset. A later rebind updates only the live slot.
A nullable subject retains absence or passes the same selection to its
present arm. Resolve at each load and store using the checked cell width.

Read the guarded array slot before evaluating its coordinate. Check bounds
against that selection after evaluating the coordinate, even if it
replaced the array. Use [the checked layout](../booter/cod/object/AggregateObjectPlan.cod)
to compose the byte offset. A regional CoD row uses its packed stride and
the field displacement for the actual graph width. A C row uses its ABI
stride and byte displacement. The field's displacement unit does not
determine its access width. Standalone CoD records need only the field
step. Keep incoming views and lexical word layout under their own proofs.

Use this same placement when a direct field supplies a continuing
`if` or `case` arm. A prior name for the field and the projection itself
must agree. A readonly base in a retained tail still supplies a place.
A write through the writable array must be visible through that place,
and a write through the readonly selection must fail. For a protected
expression receiving a selection, give its
body and handlers the existing scalar arm context even without an outer
branch. The ordinary merge checks the actual suppliers. A `finally` can
supersede delivery. A grouped result still requests a value. See
[borrowed results](Results.md#borrowed-branch-results) and
[the field checks](../workloads/level-2/array-element-loan/regional_fields.py).

### Pointer initialization and rebinding

In the [regional field caller](../workloads/level-2/array-element-loan/regional_fields.py),
start with `CoDUInt32In32Null`. Select row 2, clear the pointer and then
select row 1.

```cod
ptr opt:UInt32 in r = rows[2].item
opt = null
opt = rows[1].item
```

After growth, write 59 to `rows[1].item`. The present arm must read 59.
Writing 23 through that arm must update row 1 and preserve its neighbors.
Expect **59 7 23 19 41**, just as for initialization from row 1. Omit the
last statement and the null arm gives **91 7 59 19 41**. CoD v0.8.0
[binding and access](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Storage.md#binding-access-and-placement)
preserves the declared owner and access across the clear.

**Adopted for the seed and booter.** Use the same checked
[reference reception](Results.md#reference-initialization-and-rebinding)
for initialization and rebinding. Make only the relative position optional
in a managed pointer selection. The compiler type must require the actual
target owner binding and physical layout in both states.

```text
managed pointer selection = (OwnerBinding, physical layout, position)
position = Absent | Present(relative byte offset)
```

* Keep the owner and layout on the live `ReferenceSlot` and on any saved
  selection. Clearing the slot changes only its position to `Absent`.
  A null literal takes its contract from the destination. A named pointer
  supplies its own contract even when absent. Check compatibility before
  installation. Diagnose missing evidence at the use.
* For a present target use the existing `TargetLocator`. Accept the same
  checked field selection directly or through a name. Require the proved
  physical layout even when the owner is inferred. A readonly projection
  still selects the original field. Grouping that requests a value stays
  independent. Forward the selected offset directly. Resolve it only at
  access, after checking presence.
* In the booter reuse [SavedIndexed](../booter/cod/object/LexicalSpanPlan.cod)
  for the proved regional scalar slot even when its initializer is null.
  In the seed keep the checked layout with [PreparedLoan](../seed/lang_llvm.hh)
  through delivery. Preserve each existing runtime encoding of absence.
  This requires no extra pass, runtime tag or owner record.

**Counterexamples at [a11b07f](https://github.com/e-wrks/cod-seed/commit/a11b07f1c5dc340d33bdd56b2e7dfdded577753e).**
Both booters rejected the final assignment even without the clear. A
named pointer to the same field worked. The seed preserved row 1 through
a move. With a readonly array view and inferred owner, both booters
silently read 41 after the array wrote 59. Check that the retained read
sees 59 and that a write through the readonly view is refused.

**Regional scalar coverage.** The booter requests a retained initializer
for a local pointer without changing the array operation. A checked
inline field keeps its regional placement through readonly reception.
The plan supplies the same owner and cell layout for a typed empty slot.
Rebinding compares the selected cell widths after type and access checks.
An existing narrow offset can supply an ordinary pointer formal only
with matching cell width and the proved regional controller. Packed
lexical fields still cannot supply ordinary lexical word loans.

The seed uses the same regional cell selection for initialization and
replacement on the proved named and inline paths. It can save the result
of a rebind before another statement clears the source. Discarding that
result needs only the position store. Both compilers keep the original
selection for a prepared deferred call. The
[regional pointer checks](../workloads/level-2/array-element-loan/regional_pointers.py)
cover initialized CoD and C rows at both regional widths. Standalone
regional C construction, scoped capture of a present arm and broader
nullable result delivery remain separate.

### Pointer copies, captures and forwarding

In the [regional pointer caller](../workloads/level-2/array-element-loan/regional_pointers.py),
`show` prints 91 for absence and otherwise reads the selected field.
Start with `opt` bound to row 1. Register `defer show(opt)` followed by
`defer { show(opt) }`. Clear `opt`, grow the region and write 59 to row 1.
At scope exit expect **91 59**. Start instead with `opt` null and bind it
to row 2 after registration. Row 2 still holds 41. Expect **41 91**.
CoD v0.8.0 [deferred execution](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/ResultsAndCleanup.md#deferred-registration-and-execution)
fixes when each call selects its argument.

**Adopted for the seed and booter.** Reuse the
[managed pointer selection](#pointer-initialization-and-rebinding)
at every boundary. Require the actual `OwnerBinding` and physical target
layout in the enclosing type. Making the entire `TargetLocator` optional
would discard both facts on the absent path.

* **Copy or forward.** Select once when preparing a copy, ordinary
  pointer argument, relay or result. Pass the checked selection intact,
  including through cleanup. A copy gets its own binding. Clearing either
  slot leaves the other selection intact. Later writes to a shared target
  remain visible through each present selection.
* **Capture.** Pass the [live slot](CallEntry.md#capturing-a-nullable-binding)
  when the body designates the supplying binding. Even an initially
  empty slot needs the actual owner and layout for a later selection.
* **Receive.** Require compatible owner, access, lifetime and layout
  even for absence. Two [typed nulls](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Storage.md#owner-qualified-construction)
  from different owners cannot satisfy one shared owner role, even at equal
  widths. A cleared slot and an initially empty slot with the same
  contract must admit the same calls. Only a present position can supply
  a target for [immediate access](#no-early-address-preparation).

Carry the proof through the booter's `WordPosition` and the seed's
`PreparedLoan`. Remove paths that accept a bare offset or infer layout
from presence. Diagnose missing evidence at the use. This needs no
extra pass, descriptor word or runtime tag.

### How to interpret a location

| Target owner | Retained representation |
| --- | --- |
| Lexical scope or intrinsic region | Byte offset from the actual owner's backing base. Use the current base for each access. |
| `handle` | Native absolute pointer under the particular lender and its loan duration. |
| `crt` | Native absolute pointer under the allocation's lifetime. An interior loan confers no release authority. |
| `static` | Stable read-only program image location with its declared layout. |

The owner of a materialized slot determines how to find that slot. Its
contents follow the target owner in the table. Even if S equals O, the slot
offset and target offset have different meanings. A [stored graph edge](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#graph-edges-and-backing-movement)
stays within its backing and uses that backing's 32- or 64-bit format.
A nullable graph edge uses zero for absence. A nongraph loan can cross
owners. Its private carrier need not have the width or null encoding of a
stored edge. Respect [native borrowed locations](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/NativeInterop.md#borrowed-locations)
when crossing a C boundary.

### No address-to-offset conversion

In the [named array caller](https://github.com/e-wrks/cod-seed/blob/7375e5b986cdce190795e24e94ee0874a7f559c4/workloads/level-2/sum-arguments/indexed.py#L100-L127),
bind `const ref arguments = table.rows`. Insert `const ref copy = arguments`
and pass `copy[coord()]` to the readonly reader. The coordinate prints 71.
The next argument prints 73, grows the backing and writes 59 to the
selected row. Expect **71 73 59** with any number of copies.

**Resolution is one-way in the seed, booter and planned production
compiler.** Only the immediate read or write may consume a
[resolved payload address](https://github.com/e-wrks/cod-lang/blob/v0.8.3/docs/Glossary.md#owner-and-payload-addresses).
It supplies no target identity. Never retain it, compare it to identify
a managed target, convert it to an offset or pass it as a direct loan.
This holds even when the base cannot move.

* Keep the [typed locator](#representation-decision) through selection
  and delivery. Use the actual owner and selected position for managed
  [identity comparisons](#reference-identity-and-absent-targets). When an
  operation needs a live binding, retain its slot. The address of a
  [stored edge](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Regions.md#graph-edges-and-backing-movement)
  serves only to read or write that cell. Decoding the edge supplies the
  target position.
* Give the read or write the locator. Resolve it inside the code that
  emits that access. Never return a `ResolvedAddress` to the selector
  or receiver. Exclude it from [offset sources](#sources-of-managed-offsets)
  by type, including through casts, raw command slots and fallback helpers.
  If evidence is missing, diagnose the use. Preserve independently proved
  [fixed storage](#storage-access-for-each-borrowed-target) and the
  [native loan contracts](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/NativeInterop.md#borrowed-locations)
  as distinct alternatives. Neither can manufacture a managed locator.

**Comparison at 7375e5b.** With zero, one and two extra local copies,
the first booter gave the expected trace in both regional widths for
sum and product rows. Before the coordinate it emitted zero, one and two
base subtractions respectively. The [name read](https://github.com/e-wrks/cod-seed/blob/7375e5b986cdce190795e24e94ee0874a7f559c4/booter/cod/object/ModuleLowering.cod#L13958-L13982)
resolved the selection and [binding](https://github.com/e-wrks/cod-seed/blob/7375e5b986cdce190795e24e94ee0874a7f559c4/booter/cod/object/ModuleLowering.cod#L6688-L6699)
recovered its offset. The [seed](https://github.com/e-wrks/cod-seed/blob/7375e5b986cdce190795e24e94ee0874a7f559c4/seed/lang_llvm.hh#L5453-L5481)
kept the position throughout for this named field.

**Binding and indexing.** The [booter](../booter/cod/object/ModuleLowering.cod)
uses `ArrayPositionSource` for both operations. The checked sources are
the guarded local, the formal and the stored array edge. Read a live
alias slot at selection. Copying its selection into a local saves that
position, even when the alias is subsequently rebound. At an index,
select before the coordinate and resolve a temporary header afterward.
Keep the position for [row delivery](#retaining-an-indexed-row).
A missing position proof on these paths stops lowering.

The [seed](../seed/lang_seed_bodies.hh) carries regional placement into
an ordinary named array slot call. The caller still supplies its slot.
The checked placement lets the nested product reader take the row
position from the [existing array selection](../seed/lang_llvm.hh).
At 4c90e25 a sole `ref var` input lost this evidence. A second input
with the same owner could hide the defect. The [selection checks](../workloads/level-2/sum-arguments/README.md#array-selection-through-binding)
exercise both arrangements with movement. For [fresh allocation and
initialization](#receiving-a-reserved-target), require the original
position directly. Native loans retain their own contracts.

### Receiving a reserved target

Use the existing [typed alternatives](#representation-decision) at both
ends of [construction](BackingAndConstruction.md#preserve-the-reservation-through-initialization).
A managed initializer takes the reservation's locator. When construction
supplies a reference, its receiver takes the same typed locator.
Exclude `ResolvedAddress`, raw words and failure results from both
interfaces by type. Keep [actual owner and controller](#actual-owner-identity-and-storage-access)
separate. At a join preserve [direct storage](#storage-access-for-each-borrowed-target)
as a distinct alternative with its own proof. Diagnose a missing
placement proof at the use.

* In the seed, keep the [reservation offset](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_llvm.hh#L892-L929)
  in `TargetLocator` or `ArrayPlace` with the checked layout. Use the
  existing [scalar initializer](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_llvm.hh#L8895-L8906) inputs for owner,
  offset and byte count. Follow the [fixed storage selection](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_llvm.hh#L1237-L1265)
  example when joining [array claims](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_llvm.hh#L1022-L1046).
* In the booter, carry the [reserved position](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/booter/cod/object/ModuleLowering.cod#L7182-L7206)
  and extent alongside the checked owner and layout. Keep that position
  available to [record initialization](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/booter/cod/object/ModuleLowering.cod#L12531-L12543) and
  [array binding](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/booter/cod/object/ModuleLowering.cod#L6682-L6712). Pass it through the same
  receipt used for a checked selection. Keep the temporary header or
  field address private to the access.

Apply this at the producer and its receivers together. Reuse the current
placement and completion checks without another pass or runtime tag.

### Sources of managed offsets

**Never derive a managed offset from an absolute address.** This applies
even when the base is known and unchanged. If [cleanup moves the backing](Results.md#returning-a-managed-reference),
subtracting the new base from the old address loses the selection.
Even without growth a receiver can mistake an offset for an address.
Given a formal `a:UInt64 in O` holding 41, bind
`ptr k:UInt64 in O = if (true) { a } else { a }`. At
[0fce719](https://github.com/e-wrks/cod-seed/commit/0fce7196e962dba6cd028c9f9ae96ae70a1b3fcb)
both booters took the null arm at both region widths. The join delivered
an offset. [Pointer reception](https://github.com/e-wrks/cod-seed/blob/0fce7196e962dba6cd028c9f9ae96ae70a1b3fcb/booter/cod/object/ModuleLowering.cod#L6472-L6505)
subtracted the base again. The seed gave 41. Initializing `k` directly
from `a` gave 41 on all three drivers.

**Adopted for all managed reference paths.** Keep offset construction
inside these operations on the existing [typed selection](#layout-belongs-to-the-selected-target).

* Placement supplies the [reserved position](#receiving-a-reserved-target).
  An inline projection adds the checked byte displacement once and
  supplies the projected layout.
  An indexed projection still reads the header and checks bounds.
* Selecting a [live slot](CallEntry.md#stored-selections-and-live-slots)
  reads its current position. Reading a [stored edge](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Regions.md#graph-edges-and-backing-movement)
  decodes its position under the actual backing format. A store encodes
  the checked position. These operations may resolve the slot or edge
  cell itself. They need no address for the selected target.
* Forwarding preserves the locator. A join takes the reached selection.
  Keep the actual owner and physical layout through absence. Check
  access, lifetime and owner compatibility at each receiving boundary.

In the booter let the checked `WordPosition` alternative identify the
position source. In the seed let `PreparedLoan` deliver the corresponding
`TargetLocator`. Require the complete selection at managed save and
forwarding interfaces. Keep raw command slots and LLVM operands inside
emission. Provide no constructor or adapter from a raw word, unclassified
operand or `ResolvedAddress`. Resolve only for an immediate access.

Migrate producers and consumers together and delete the old reverse
conversions. Include copies, rebinding, aliases, captures, projections,
stored edges, ordinary and generated calls, deferred arguments, returns
and individual view components. Diagnose missing evidence at the use.
The [native and static contracts](#how-to-interpret-a-location) stay separate.
This requires no new pass, runtime tag or calling convention.

### Layout belongs to the selected target

In [SavedField](../workloads/level-2/array-element-loan/SavedField.cod),
use eight `data "C"` rows with a `UInt8` item. After binding `chosen` and
`alias`, receive the field through a case expression before growth.

```cod
const ref other = case true of {
    true -> { alias }
    false -> { chosen }
}
```

After writing 59 to `rows[1].item`, print `other` and write 23 through it.
Then print row 1's tag, item and tail followed by row 2's tag and item.
The trace must be **59 7 23 19 7 41**. At
[09ba56f](https://github.com/e-wrks/cod-seed/commit/09ba56fb4ee7d29d4ca07059ada3fdf681267ade)
both booters produced **59 7 23 0 0 0**, even without a move. The read
found the right byte. The write used a whole word. Another reference
copy or a present pointer pattern carried the mistake forward.
CoD v0.7.3 requires the [selected target and its access](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Storage.md#binding-access-and-placement)
to survive a [join](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/ResultsAndCleanup.md#establishing-a-callable-result)
and [backing movement](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Regions.md#graph-edges-and-backing-movement).

**Adopted for every managed selection in the seed and booter.** Make
the checked owner binding, typed relative byte offset and physical
target layout inseparable in the compiler interface. Only a producer
with all three facts can construct a present locator. An absent `ptr`
keeps its checked owner and layout contract without a target offset.

* **Establish layout at placement or projection.** A lexical UInt8 cell
  can occupy a word while a C UInt8 field occupies one byte. For known
  scalar storage distinguish byte, four-byte and word access. When an
  incoming role admits different placements, carry the proved lexical
  and packed alternatives with its existing layout controller. A field
  projection adds its displacement once and supplies the field layout.
  Row stride, stored edge width and [index type](ArrayIteration.md#index-types-and-element-representation)
  cannot supply the target width.
* **Pass one checked selection.** Copies, argument preparation, results
  and deferred calls retain the selected offset. A live capture or
  place alias keeps the actual slot and the means to select its current
  target under O, which can differ from S. Require compatible layout, owner
  and access on a rebind and on every continuing arm of a
  [join at any depth](Results.md#borrowed-branch-results). Select
  once on the reached path. Preserve restrictions on the receiving view.
* **Use the same layout for resolution and access.** Consumers accept
  only the complete locator. Remove paths taking loose words or an
  optional width. Derive the required extent and the load or store from
  the same layout. Match scalar layouts exhaustively. Only the word
  case selects a word access. Check compatibility at both ends of a call,
  including generated and generic calls. Diagnose missing or incompatible
  evidence at the use before publishing output.

Reuse the booter's [WordPosition](../booter/cod/object/LexicalSpanPlan.cod)
and [loan preparation](../booter/cod/object/ModuleLowering.cod), and the
seed's [ReferenceSlot, PreparedLoan and TargetLocator](../seed/lang_llvm.hh).
For example, a booter `SavedIndexed` fact can identify the offset by
its table position and require the owner and layout in that alternative.
In the seed, keep the complete locator through loan preparation and
delivery. The types prevent omission. Producers still have to establish the
correct layout and owner. Share a proved owner context across selections.
Static layout evidence stays in the compiler. This needs no additional
pass, runtime tag, per-element owner record or calling convention change.

**Migration remains open.** Convert producers and consumers together and
remove the bypasses they replace. Check the [saved field and call controls](../workloads/level-2/array-element-loan/saved.py)
and [nullable receipts](../workloads/level-2/array-element-loan/receipt.py)
with neighboring values intact. Check the supplying span separately.
At 09ba56f a scoped procedure capturing the saved byte requested one
byte but lacked the caller's span. A correct width alone cannot recover
the owner. See [remaining migration](#unfinished-migration).

### Managed targets before CoD 2.0

In [ByteStream](../booter/library/pcl/ByteStream.cod), a parser lends
`past` to a helper and a synchronous body reads the resulting byte limit.
Even a loan written after the body exposed the same problem in this
reduction.

```cod
using symbol "std:io" @print
proc invoke(here body() -> void) -> void { body() }
proc test() -> void {
    val past <- 17:UInt64
    invoke() {{ behave @print(past) }}
    const ref prior = past
    behave @print(past)
}
test();
```

Both reads must give 17 with or without `prior`. At [3c5ff6c](https://github.com/e-wrks/cod-seed/commit/3c5ff6c3cccfe1e04d28e2dd7e812cba966c7e09)
the seed gave both values. Adding the unused loan made both booters
reject the earlier read during lowering. The loan placed the word in
backing and capture could no longer read it. Copying 17 into the callback
would miss a write between two visits. CoD v0.7.3 requires
[live lexical access](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Calls.md#direct-lexical-access).

**Adopted for all managed targets.** Place addressable lexical and regional
targets in their actual owner's backing. Independent values can stay in
registers or on the stack. Apply the [same location rules](#how-to-interpret-a-location)
to scalar cells, products, sums, text and arrays. Keep an owner association
and relative offset with the target layout for each retained selection.
Resolve an address only for the immediate access. A synchronous body
reads its supplier's live slot each time. A prepared argument retains
its original selection.
Neither operation extends the target's lifetime.

**Remove every escape-based shortcut** under the [pre-2.0 rule](README.md#correctness-during-bootstrap).
An unrelated loan, the number of arguments or the absence of visible
growth cannot justify retaining a direct address. Convert each producer
and its callers, views, returns, captures and cleanup together. Delete
the old branch and any flag used only to select it. Preserve the checks
for matching owners, valid loans, layout and safe publication. Keep a
located refusal until the replacement can preserve the operation.
The [implementation map](#implementation-map) records incomplete paths.

### Required accesses when discarding

Use [typed result reception](Results.md#discard-and-reception) in both
compilers. A discarded result gives the consumer no reason to resolve
an address. Each operand still has its own use.

* For `a[idx()]:void`, evaluate the array and coordinate once in order.
  Keep the header access and bounds check. An index of 9 into three
  elements must still fail. On success, omit the final element address
  and load when only the discarded result would need them.
* For `x <- 19`, resolve the destination for the write. Skip the read
  back for a discarded result. For `(x = y):void`, the slot still
  [receives the selection](Results.md#reference-initialization-and-rebinding).
  Store the position once. Do not resolve the installed target to
  produce an unused assignment result.
* For a call returning a borrow, preserve the selection through callee
  cleanup. After normal completion, `borrow(x):void` needs no target
  address. `val n <- borrow(x)` reads the target then.
  `const ref keep = borrow(x)` retains the locator for a later access.

At [0fce719](https://github.com/e-wrks/cod-seed/commit/0fce7196e962dba6cd028c9f9ae96ae70a1b3fcb)
the seed and first booter both resolved the unused borrowed scalar
after cleanup. The booter already skipped that lookup for
`defer borrow(x)` but performed it in `defer { borrow(x):void }`.
Preserve their different [argument preparation times](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/ResultsAndCleanup.md#deferred-registration-and-execution)
while sharing the discard rule.

### No early address preparation

[SharedLoan](../workloads/level-2/argument-defaults/SharedLoan.cod) calls
[`borrow`](../workloads/level-2/argument-defaults/Loans.cod) with
`borrow(first -> a, advance(first, last) -> b)`. The first operand selects
a cell holding 17. The second grows the same backing, writes 41 to that
cell and returns a different cell. Reading the returned selection must
give **41**. A snapshot would give 17. Repeating the selection after a
rebind could choose another cell.

**Never prepare an absolute address for a managed reference.** Apply this
to every operand, including the receiver and the last or only argument.
Follow the [CoD v0.7.3 evaluation order](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Calls.md#argument-binding-and-defaults).
Perform selection and its required checks once at the prescribed point.
The callee can itself move the backing before the first access, so even
entry is too early to resolve a target for later use.

* Represent a selected managed target only by a `TargetLocator` with a checked
  `OwnerBinding`, typed relative byte offset and [physical layout](#layout-belongs-to-the-selected-target).
  Preserve explicit absence under the same owner for a nullable
  selection. Share a proved owner context across arguments while
  keeping their selections independent.
* Give [offsets and resolved addresses](#sources-of-managed-offsets)
  distinct compiler types, including the slots naming them in lowering.
* Preserve the locator through entry, forwarding, returned loans, captures
  of a selection and [deferred calls](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/ResultsAndCleanup.md#deferred-registration-and-execution).
  For live access carry the `ReferenceSlot` and select its current contents
  at use. Locate a managed slot relative to its own owner S. Resolve the
  selected target under O only for the immediate read or write.

Use the [existing representation split](#representation-decision) in both
compilers. Unpack to machine words only at emission. Remove every
direct-address fallback for managed loans, including generated calls.
Missing owner, offset or layout evidence requires a located refusal.
This needs no extra pass or runtime tag.
The [native and static contracts](#how-to-interpret-a-location) remain separate.

**Seed coverage in progress.** The actual owner placement and the borrowed
input together select regional transport at specialization and entry.
This applies to required and nullable scalar inputs and to ordinary
product, array and text loans, including explicit inputs beside a
supplier. A view result does not disqualify a regional input.
`PreparedLoan` selects the current offset from a checked slot, a delivered
regional result, or a checked inline or indexed projection. Reading a
stored edge is an immediate access. Its decoded target survives the next
operand. An unrepresented producer for this input gets a translation limit.
For this proved regional placement the existing owner arguments carry
the controller word under the [regional binding](#actual-owner-identity-and-storage-access).
For a regional name returned from a slot with a proved formal owner,
the seed carries the position directly into pending completion. In
`SharedLoan`, `advance` can rebind its formal during cleanup without
changing the returned target. A cleanup write to that target remains
visible. `borrow` also preserves an absent input through this return.

`ModuleGraph` passes a captured string table on to `visit_child` in the
scoped dependency handler. For a retained regional record, the handler
and the delayed supplier block borrow the original offset slot. Its
owner association remains live when an earlier call grows that region.
The captured slot starts after the handler's explicit inputs. This does
not establish transport for arbitrary dynamic or generated entries.

**Checked supplier and argument coverage.** When `ByteStream` lends
`past`, the supplier needs the same live cell on every visit, including
when the loan appears later in the enclosing body. The capture layout uses
the word position to pair the supplier's slot with its owner anchor.
For a local UInt64 value materialized for a required reference, reserve
the value's own cell on reception. A change through either path must
still reach that cell after growth. A captured reference to a separate
value sees that value instead.

For a deferred call registered inside a supplier the outline can disappear
before the registration drains. For a required UInt64 formal in the
supplying procedure, keep its selected offset in the registration and
reuse the enclosing incoming owner view at drain. Check that the owner
covers the drain. A deferred block consults the live slot when it runs.
[SupplierCall](../workloads/level-2/loan-forwarding/SupplierCall.cod)
distinguishes these by rebinding the formal between registration and growth.

When `ModuleGraph` forwards `binding_workspace` through `with_source`,
the supplying activation checks initialization as it installs the
captured slot. The outline reads the offset from that slot. Testing
the enclosing local again in the outline would consult a different
activation. [Guard](../workloads/level-2/loan-forwarding/Guard.cod)
keeps the use inside the establishing branch.

For the booter's placed scalar inputs, `LoanOperand` distinguishes an
existing offset, an inline field displacement from a retained receiver,
and explicit absence under the argument's owner. A packed field uses
the owner's layout at selection and its scalar width at access. A later
argument can move the backing, as can the callee. Both accesses resolve
from the live controller. See [SmallField](../workloads/level-2/loan-forwarding/SmallField.cod).

`apply_receipt_branch` lends two Boolean cells to `receipt_formal` under
one owner. A full lexical word holds each cell. Reserve and access that
extent even when the declared value needs one or four bytes in a region.
The callee uses the shared incoming backing to locate both cells, and
the actual layout to select the extent and load or store width.
The [Flags](../workloads/level-2/loan-forwarding/Flags.cod) control
writes opposite values after growth. Retaining a loan to an unrelated
array element in that activation must leave both cells distinct.
This covers the ordinary word path. A packed array element needs its
own proved stride and access before it can be passed to such a formal.

At `prepare_case_pattern`, `report.regional_roles` is an inline Boolean
in a borrowed product. The enclosing call passes it through another
formal to `prepare_reference_case`. For this selection, `InlineOffset`
adds the field displacement to the retained product position. Convert
the lexical word index to bytes once. Choose a packed displacement
only under a regional layout controller. A lexical layout can still use
a moving backing. A field storing a reference requires reading the
edge instead. [FieldFlag](../workloads/level-2/loan-forwarding/FieldFlag.cod)
exercises the inline projection at different lexical and packed offsets.

**Remaining work.** `OtherOperand` still reaches existing lowering for
unconverted producers. Retire address preparation and conversion there
as each producer and its receivers acquire checked locator evidence.
This includes computed and indexed selections, adaptive and generated
calls, and the remaining fixed lexical paths in both compilers. A
rebindable local saving a regional field and a [scalar initializer
that moves its backing](BackingAndConstruction.md#preserve-the-reservation-through-initialization)
also need independent corrections. Passing
the argument cases does not verify these destinations.

### Managed array storage

In [NativeRow](../workloads/level-2/array-size-iteration/NativeRow.cod),
`replace(rows)` installs a new array through a `ref var` parameter.
The caller must print **7 41** with or without the unrelated `Growth`
allocation. Removing it exposed a mismatch. The callee supplied an offset
and the caller read it as an address.

**Adopted for both bootstrap compilers.** Allocate managed arrays in their
actual owner's backing from construction. This includes lexical arrays of
products, sums and `data "C"` records. C layout determines field offsets and
stride. The [owner](#how-to-interpret-a-location) determines how to locate
the array. Native loans and static image data keep their own contracts.

Registers or fixed stack storage are optional only for an independent
lexical array of scalars whose representation rules out retaining a
reference to the array or an element. If deciding this requires inspecting
uses, use backing. Scalar width alone proves nothing. Accept the extra
reservations during bootstrap and preserve allocation failure and cleanup.

Share the array's `OwnerBinding` across its elements. Give each saved
selection its own relative `TargetLocator`, including after the array
binding changes. For a stored `ref` or `ptr`, distinguish the slot from
the selected target and preserve absence. The [locator](#layout-belongs-to-the-selected-target)
requires the actual element or projected field layout along with the
owner and offset. Resolve to a `ResolvedAddress` only for immediate access.
This requires no per-element owner record.

Apply the [index type rule](ArrayIteration.md#index-types-and-element-representation)
at initial binding, rebinding and forwarding. Changing the index domain
alone must preserve the element layout, access and target selection.

**Migration is open.** Remove placement and forwarding branches based on
inferred non-escape, sibling allocations or predicted stability. Convert
construction, calls, replacement, indexed operations, views and captures
together for each affected caller. Keep the checks for valid loans and
matching owners. Diagnose unsupported paths at the use. The fixed array
paths described below record [remaining work](#indexed-row-follow-up).
This policy uses the [allocation freedom](https://github.com/e-wrks/cod-lang/blob/v0.7.3/design/RegionalAndLexicalStorageRefactor.md#physical-allocation-and-optimization)
in CoD v0.7.3 and preserves [backing movement](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Regions.md#graph-edges-and-backing-movement).

### Retaining an indexed row

For [a readonly inline sum or product argument](CallEntry.md#readonly-arguments-from-indexed-rows),
the array supplies the owner and the indexed read selects one target.
The borrower must see later writes to that row, including a change of
the active alternative. Eligibility for bits transfer cannot establish
that an address will remain valid.

**Adopted for both compilers.** Require the existing [typed selection](#representation-decision)
at preparation, entry and forwarding. A managed row requires a
`TargetLocator` containing its actual owner binding, byte offset and
complete row layout. Give direct reception its own alternative requiring
proof of permitted fixed storage. Diagnose missing placement at the
argument. A managed loan cannot accept a `ResolvedAddress`, fall through
to `OtherOperand` or substitute a value copy.

* Retain the original array position across coordinate evaluation.
  Use the current backing for the header check. Add the checked data
  displacement and ordinal times the [physical stride](BackingAndConstruction.md#inputs-to-layout-selection)
  to that position once. Share the owner binding. Share a storage view
  only where it serves [each target's placement](#storage-access-for-each-borrowed-target).
  Retain each row's layout with its offset. Keep
  [owner identity and storage access](#actual-owner-identity-and-storage-access) distinct.
  Resolve only at a tag, payload or field access, including after growth
  inside the callee.
* In the booter, reuse `IndexArray` and the `SavedRow` proof for the
  supported layouts. Carry the resulting selection through `LoanOperand`
  and aggregate receipt. In the seed, pass the position from
  `select_indexed_place` through `PreparedLoan`. Preserve the storage
  alternatives at adaptive receipt.
  Neither path may [recover the offset from an address](#sources-of-managed-offsets).
  This needs no new traversal, per-element owner record or runtime tag.

At [6c8cffd](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/booter/cod/semantics/OperandChecking.cod#L2906-L2921),
the sum formal requested a locator only for non-bits storage. Both booters
passed an already resolved row address across the second argument.
The client passed when that argument allocated an eight-element byte
array in the same owner. With 1048576 elements it terminated with signal
11 after [one observed move](../workloads/level-3/fixity-expressions/observe_move.c)
in lexical storage and in 32-bit and 64-bit regions. The product control gave
**71 73 59** after movement. The seed gave that trace with regional moves
and no observed lexical move. The lexical product control in the booter
and the [adaptive seed argument](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/seed/lang_llvm.hh#L5521-L5540)
still converted an address back to an offset. Remove that conversion
alongside the stale address path.

**Bootstrap implementation.** [Word placement](../booter/cod/object/LexicalSpanPlan.cod)
records the selected loan on its argument. [Call lowering](../booter/cod/object/ModuleLowering.cod)
keeps an incoming array's position across the coordinate, checks the
current header and forwards a row selection. The receiver keeps it
across a case scan. [Seed argument preparation](../seed/lang_llvm.hh)
passes the selected position directly for an adaptive aggregate input.
[Indexed.cod](../workloads/level-2/sum-arguments/Indexed.cod) and its
[variants](../workloads/level-2/sum-arguments/indexed.py) exercise these paths.

The array itself can be a stored field, as in
[NameResolution](../booter/cod/semantics/NameResolution.cod) when
`same_member_name` borrows `caps.members[i]`. Capture the selected
array edge before evaluating the coordinate. Use the checked field
offset and storage width. The coordinate can replace the field, so
a second read of that field could select a different array. Keep the
original position and use the current backing for the bounds check.

In [GenericBodyChecking](../booter/cod/semantics/GenericBodyChecking.cod),
`const ref arguments = members.arguments` saves the edge in a lexical
binding. Read the initialized binding when selecting `arguments[i]`.
Keep the actual owner and the checked array representation. A later
replacement of the field leaves the earlier binding intact. For a
`ref var` array formal, load the current selection from the caller's
slot just as for an ordinary read. Retain that selection across the
coordinate in both cases.

### Inline elements and reference slots

Saving `entries[1]` selects the entry worth 17. Replacing both slots
leaves that loan intact. Restoring slot zero from `kept` after growth
must print **17 41** under CoD v0.8.3 [place selection](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#payload-transfer-and-place-selection)
and [backing movement](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Regions.md#graph-edges-and-backing-movement).

```cod
default UInt64
using symbol "std:io" @print
array Growth[UInt64]:UInt8
region Store {}
data Entry { n:UInt64 }
array Entries[(val | ref | ptr) T, I][I]:T

proc demo() -> void {
    own region g:Store <- make region(32 -> ptr_bits) {}
    const ref item = make Entry in g { n <- 17 }
    const ref other = make Entry in g { n <- 41 }
    const ref entries = make Entries[ref Entry, UInt64](2, item) in g
    const ref kept:Entry in g = entries[1]
    entries[0] = other;
    entries[1] = other;
    const ref more = make Growth(1048576:UInt64, 7:UInt8) in g
    assert more[1048575:UInt64] == 7:UInt8;
    entries[0] = kept;
    behave @print(entries[0].n)
    behave @print(entries[1].n)
}
demo();
```

**Adopted for the seed, booter and planned production compiler.**
Use the [existing representation](#representation-decision) for
[loans](#retaining-an-indexed-row), local bindings and
[indexed writes](ArrayIteration.md#indexed-value-transfer-and-reference-binding).
Enforce three distinct inputs at the operations that consume them.

| Checked selection | Position retained | Permitted use |
| --- | --- | --- |
| Inline element | Element position in the original array with its physical layout | Lend that row or transfer into it with the required access. A later transfer changes what the loan reads. |
| Reference slot | Slot position in its storage owner with the edge width and target contract | Load the edge once for a read or loan. Rebinding writes the slot without following the old edge. |
| Selected target | Offset from the loaded edge or an independently selected replacement, with the actual target owner and layout | Save, forward or access that target. Replacing the source slot cannot redirect the loan. |

Return the inline element position or a `ReferenceSlot` as distinct
alternatives of the checked selection. An inline loan takes its
`TargetLocator` directly from the row layout and position. A loan
through a slot takes its locator from the decoded edge. Keep null
encoding and presence checks with the edge. A rebind takes the writable
slot and a compatible selection under the required owner. Neither input
can take a bare offset or a `ResolvedAddress`. Keep the
[storage controller](#actual-owner-identity-and-storage-access) separate.
Resolve against current backing only for the immediate access. Enforce
[no address-to-offset conversion](#no-address-to-offset-conversion)
at every receipt. Keep proved fixed storage separate and diagnose
unproved placement. Reuse the existing variants and sum types without
another pass, runtime tag or per-element owner.

**First repair the saved reference.** At b2b40b4 both booters and the
seed terminated with signal 11 after [one observed move](../workloads/level-3/fixity-expressions/observe_move.c)
in independently linked runs with 32-bit and 64-bit regional edges. Reading
`kept.n` after growth also failed. Reducing the size and last index to
2 and 1 gave **17 41**. Omitting the last binding gave **41 41**.
Changing `item.n` to 23 after replacing the slots must give **23 41**
through the restored loan, ruling out a payload copy.

* The [booter binding](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/booter/cod/object/ModuleLowering.cod#L6565-L6598)
  retained `IndexArray` but missed the [decoded reference element](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/booter/cod/object/ModuleLowering.cod#L9416-L9466).
  The [seed binding](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_seed_bodies.hh#L8945-L8970)
  also saved an address. The final binding subtracted a new base from
  that old address. Reuse the edge selection already made for a
  [seed readonly argument](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_llvm.hh#L5630-L5641).
  The direct argument exposed [a split between commands](CallEntry.md#readonly-arguments-from-reference-arrays).
* For the inline sum in [Indexed.cod](../workloads/level-2/sum-arguments/Indexed.cod),
  save a regional row holding 17, transfer 59 into it and inspect the
  saved loan after growth. Expect **59**. The seed's [inline selection](https://github.com/e-wrks/cod-seed/blob/b2b40b43fe3b6680f4d77e396a59588392216039/seed/lang_checked_program.hh#L507-L515)
  missed sums and the moving run failed. The booters refused that saved
  sum subject. The product control gave **59** on all three drivers.

### Receiving a reference array element

In [the call that grows the region](CallEntry.md#readonly-arguments-from-reference-arrays),
save `const ref kept:Entry in g = entries[coord()]` first. Execute the
second argument's statements through `item.n <- 23` before calling
`read(kept, 0:UInt64)`. Print that result and `entries[1].n`. Both this
form and the direct call must give **71 73 23 41** under CoD v0.8.3
[reference binding](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#payload-transfer-and-place-selection)
and [relocation](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Regions.md#graph-edges-and-backing-movement).

**Adopted for the seed, booter and planned production compiler.** Reuse
the [array selection](ArrayIteration.md#indexed-value-transfer-and-reference-binding)
and [ordinary loan receipt](#retaining-an-indexed-row). Retain the
array position across the coordinate and check bounds once. The
[element representation](#inline-elements-and-reference-slots) determines
how the checked target reaches both local and argument receipt.

* For an inline row, take its position and layout directly.
* For a reference element, load the edge once at the slot owner's
  edge width. Build the `TargetLocator` from the decoded target offset,
  actual target owner and target layout. That layout determines the
  extent needed to read `Entry`, even when the edge occupies fewer bytes.

Carry that selection through later arguments, cleanup, entry and
forwarding. Resolve the target only at an immediate access. Keep
the writable slot separate for indexed reference binding. Reuse the
existing checked alternatives without another traversal, runtime tag
or per-element owner.

**Migration at 4b2cc69.** The booter [plans the slot and target extents](https://github.com/e-wrks/cod-seed/blob/4b2cc69eb96580f0ef63fd087d84bec8eeec479d/booter/cod/object/AggregateObjectPlan.cod#L2134-L2148),
but its [saved row receipt](https://github.com/e-wrks/cod-seed/blob/4b2cc69eb96580f0ef63fd087d84bec8eeec479d/booter/cod/object/LexicalSpanPlan.cod#L522-L540)
and [local retention](https://github.com/e-wrks/cod-seed/blob/4b2cc69eb96580f0ef63fd087d84bec8eeec479d/booter/cod/object/ModuleLowering.cod#L6583-L6596)
only recognize inline indexing. Pass the loaded edge into the same
typed receipt. Comparing `read(entries[1], 0:UInt64)` with
`read(item, 0:UInt64)` in the separate reader shows two extra
[address-to-offset conversions](#no-address-to-offset-conversion)
in the first booter, one for the [array header](https://github.com/e-wrks/cod-seed/blob/4b2cc69eb96580f0ef63fd087d84bec8eeec479d/booter/cod/object/ModuleLowering.cod#L9468-L9485)
and one for the [resolved target](https://github.com/e-wrks/cod-seed/blob/4b2cc69eb96580f0ef63fd087d84bec8eeec479d/booter/cod/object/ModuleLowering.cod#L1926-L1934).
The inline control adds zero. The [seed direct call](https://github.com/e-wrks/cod-seed/blob/4b2cc69eb96580f0ef63fd087d84bec8eeec479d/seed/lang_llvm.hh#L5657-L5667)
already passes the selected offset for both forms.

With 32-bit and 64-bit regional edges, passing the element directly to
the imported reader gave the expected trace on the seed and first
booter. The seed rejected the saved argument for lack of a checked
locator. For that argument the first booter kept a resolved address
across growth. Independent links of its bitcode and object both
terminated with signal 11 after [one move](../workloads/level-3/fixity-expressions/observe_move.c).
At 32 bits, keeping growth inside the second argument or using a small
allocation gave the expected result. Fix saved and direct receipt together.

### Storage access for each borrowed target

In [Token.cod](../workloads/level-2/sum-arguments/Token.cod), the array
and a constructed delimiter can belong to the same lexical activation.
Independent roles can carry the same owner with different access views.
The array uses its span. The fixed delimiter's view retains the allocation
chain with no span. A [single role](CallEntry.md#reference-arguments-with-a-shared-owner)
can also serve both arguments.

**Adopted for both compilers.** Enforce the distinction in the existing
[selection types](#representation-decision). Owner equality consumes the
actual identity from `OwnerBinding`. Target access takes the selected
loan under that binding. Keep the two storage alternatives disjoint.
A fixed selection requires proof of direct storage.
A managed selection requires the `TargetLocator` with its offset and
physical layout. Neither the role alone nor a missing controller proves
fixed storage. Forward the selected input with its own access view,
including when parameters change order. Use that same view for the sum
tag and the reached payload. Resolve a managed position only at access.

In [ParserStorage](../booter/cod/syntax/ParserStorage.cod),
`construction_initializer` receives a `NodeLink` by value in a case arm
and lends it to `optional_syntax_link`. The snapshot made by
`ReceiveBitsField` has its own place. Check the actual receipt, owner,
sum layout and word count. Use the fixed view for that snapshot when
it stays in the allocated frame words. A `LocalProduct` placement would
instead move it into the span. Passing the fixed address with another
loan's span caused the checked compiler to fail on its first read.
[Receipt.cod](../workloads/level-2/sum-arguments/Receipt.cod) covers
both alternatives with a scalar loan in the same activation.

In the booter, settle which input carries the ordinary owner view from
the checked signature. Account for arrays, words and other records first.
If none carries the role, its first readonly bits sum can do so. For
each remaining readonly bits sum use the formal's own
`owner_chain` slot and `IncomingWordOwner` for access. Count the extra
word consistently in publication, argument passing and entry. Only the
ordinary carrier supplies the role's controller. Preserve the original
view for allocation and [other storage](#one-owner-with-several-kinds-of-storage).
In the [seed](../seed/lang_llvm.hh), receive each `PreparedLoan` using
its existing direct or relative alternative. This requires no new
owner, runtime tag or lookup table.

### Lexical slots and caller storage

When a callee binds a local reference to a caller’s lexical target, the
callee owns the slot and the caller still owns the target. Suppose a callee saves
the first selection before rebinding its formal to another variable in
the same caller. Locate the formal slot in the callee’s storage. Resolve
both target offsets against the caller’s current backing.

Use the activation’s [growable span](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/RegionalAndLexicalStorageRefactor.md#physical-allocation-and-optimization)
for addressable lexical targets. A fixed group can have a known layout
within that span. Placing it in a separate allocation with a different base
would leave the owner and offset insufficient to locate a target.
Keep the anchor outside the movable span. When forwarding a loan, preserve
the owner association along every incoming call path. A match between
native addresses cannot establish a shared owner.

Use checked call edges to establish the incoming convention. For each
role, follow its actuals to the owners that provide the backing. A relay
can forward an offset when every admitted entry supplies the corresponding
anchor. An unknown entry or a forwarding cycle by itself proves nothing.
A change of representation has to cover the receiving entry and the calls
that prepare its arguments together. Keep unsupported routes visible at
the point where this proof ends.

### Copies and returned selections

Choose the representation for all affected bindings of the actual owner.
In the lexical caller, insert `const ref local = rank` before
`update(rank, first)`. The call can move the backing while writing 41.
The retained `local` must then read **41**. Planning only the arguments
left the earlier selection pointing into the old backing in both compilers.
Follow the checked initializers and replacement sources, including copies
of indexed loans. A null pointer keeps the owner and layout with an
absent position.

At [e753b3b](https://github.com/e-wrks/cod-seed/commit/e753b3bb3e51cb031656896ccbebf4f7dd71ed59)
passing a copy of rank made the seed lose its placement evidence while
a live offset still existed. Follow the initial source through earlier
copies when choosing transport. Each copy receives its own offset at its
declaration. A later rebind changes that slot alone.

The booter could also pass one direct word beside an offset in the same
role when the caller changed `val first <- 29:UInt64` to
`ref first = make UInt64 { 29:UInt64 }`. Plan the braced construction's
own target. Reserve the word before evaluating the body. An initializer
can cause growth, so resolve the offset for the write only after the
initializer delivers its value. The reference can be rebound once the
initializer has completed.

The booter can use the span supplied by the ordinary incoming owner view.
Preserve that association through forwarding and return. In
[Loans](../workloads/level-2/argument-defaults/Loans.cod), `lend` returns
a target under L even when the caller writes the argument for R first.
Use the formal correspondence. Keep the means of resolving a locator
separate from the controller that selects regional layout or authorizes
allocation in a generic body. A missing regional controller alone cannot
prove lexical placement.

### Scalar calls and saved fields

[Storage](https://github.com/e-wrks/cod-lang/blob/v0.7.2/spec/Storage.md#binding-access-and-placement)
gives the binding and its target separate access. A borrowed
[result](https://github.com/e-wrks/cod-lang/blob/v0.7.2/spec/ResultsAndCleanup.md#scalar-result-reception)
still selects the same target after successful cleanup.

For the seed, `regional_place_result` includes ordinary required scalar
references. The same decision establishes regional input placement,
the return saved across cleanup, and the result convention at the call.
On the lexical path, an ordinary single-owner function returning void or
a scalar uses the same completed `scalar_bindings` as a procedure, both
when preparing the argument and when receiving it. A function can grow
the backing even when its result is independent.

A saved UInt64 field of a backed incoming bits product uses that product's
proved placement. Its field layout alone carries no such evidence.
[Rebinding permission](#rebinding-permission-belongs-to-the-slot) leaves
that placement unchanged. A scalar case on a backed name takes its
subject locator once.
An absent selection keeps the owner's absence representation. A present
ref arm receives the offset under that owner. Selecting again from the
subject name after a guard could pick up a replacement.

In the booter use the existing WordReference in the position table
for a field retained under a proved product role. Propagate it to
the nullable binding, case subject and present receipt. An ordinary
synchronous capture needs both the live slot and its owner view. The
slot can then change independently of the selected owner. An indexed
element on the right of a local reference rebind needs the same loan
context as the direct initializer. Independent value reads, fixed
product extents and raw pointer operations keep their own rules.

### One owner with several kinds of storage

[ParserStorage](../booter/cod/syntax/ParserStorage.cod) lends a
`ProcedureTypeSites` record and a separate word in
`read_procedure_symbol`. Giving the word a span does not place the
record there. In [WordRecord](../workloads/level-2/loan-forwarding/WordRecord.cod)
the two writes must give **41 17**, including when the word comes from
an array. Passing the two operands to one helper under a shared owner
must also preserve both targets. Treating a fixed record address as a word
offset broke that call. Keep each target's placement in the plan. Select
the incoming word backing once for its role. Continue to use the original
owner view for allocation and for other storage classes. For a role supplying a span, place each eligible
braced product in that span before its field initializers run. Require
evidence for each actual passed under this convention. Leave the
unsupported case at the use if the reservation cannot be established.

A loan of `kind.x` changes what the record itself needs. If
`inspect(kind)` writes 41, the loan must immediately see 41. Calling
`next` on the loan after growth writes 17 into that same field. Keep
the placement decision consistent for the braced products, the whole
record argument and the projected word. Each reservation has its own
offset. A shared nominal layout can establish a calling convention
but cannot identify a target or supply evidence of reservation.
The ordinary word layout of a lexical product stays independent of
the packed field offsets of regional storage.

The FieldLoan and FieldDirect cases in
[regional.py](../workloads/level-2/loan-forwarding/regional.py)
exercise a nonzero field offset beside an independent word, a sentinel
and a second instance. Check the write through the record before the
write through the word. Also check that the backing moved. A raw address
and an allocation outside the span can produce all five values without
exercising that requirement.

The caller may only pass the whole product.
[CaseSchemas](../booter/cod/semantics/CaseSchemas.cod) lends
`schema.entries` directly in one branch. In another it calls
`inspect_declaration` in ParserStorage, which lends `sites.entries`
to `optional_syntax_link`. Changing the first branch to use separate
fields and tag words would leave the second route broken. The same
issue occurs for `binary.right_operand` in ScopedTextChecking.
Follow the checked construction in the importing module and the
ordinary product formal in the defining module. Use their common
owner view even when a different word first required the span.
A forward such as `inspect((item))` uses the placement of `item`.
Resolve that association through the group without evaluating the
operand again. Otherwise the relay can receive an offset correctly
and still send a raw address to the next call.

In [NameResolution](../booter/cod/semantics/NameResolution.cod),
`bind_synonym_target` borrows `edges[declaration]`. The same activation
lends the whole array, a second product array, a path and a failure word
to `complete_synonym`. Give the initialized local product arrays their
own positions in the lexical span. Check the index once,
using the current count, and locate the row past the header at the
lexical word stride. Use the same placement proof when lending the row.
Keep the full row for a value copy. Preserve the existing narrower
callback eligibility and keep C layouts and managed reuse separate.

[IndexedRow](../workloads/level-2/loan-forwarding/IndexedRow.cod)
moves the backing in the callee before writing the second row. A
whole-array relay sees the write. A separate one-element fill keeps
the earlier row, including its boolean field. The seed still uses
direct storage for this mixed caller. A standalone `val saved <- edges[i]`
stops in checked transfer analysis before this path.

In `GenericBodyChecking`, the selected loan can also be
`operands[formal].target`. Derive the inline product's position from
the placed row and the field's checked displacement. A stored reference
has a separate target. If a relay receives the array first, select the
backing from the incoming role once. The layout still follows the
regional selector. In the seed the call needs the proved regional
placement for a declared value array of bits products so the relay can
lend a row across growth. No lexical or unknown placement is inferred.

The [relay controls](../workloads/level-2/loan-forwarding/regional.py)
group the whole array argument and lend the selected row or an inline
key after a leading sentinel. They include both regional widths and a
lexical array alone. The latter now moves on the booters even without
a sibling allocation. It remains fixed in the seed. Grouping the indexed expression itself
still stops during checked operand analysis.

`GenericBodyChecking` lends a `BodyCursor` containing scalar fields and
three array references. Separate the position of the whole cursor, each
field's position within it and the array-header position held by that
field. In an ordinary lexical record the field already holds a byte
offset. Keep it as a word. A receiving procedure uses the supplied span
to resolve the record and then the selected array. A length of zero
still has a real header. For a regional graph use the existing packed
layout and graph-edge decode once. The span used to find the record
must never select that layout.

In [ArrayFields](../workloads/level-2/loan-forwarding/ArrayFields.cod),
moving the backing inside the call must preserve the empty array,
the neighboring path and the mutable target reached through a fixed
binding. The caller observes 73 in the original array. The ordinary
lexical construction here admits inline values and required array
references under the same owner. Nullable fields, managed construction
and arbitrary references need their own placement evidence.
The trusted seed uses fixed lexical storage for this caller.

### Replacing a selected target

[CommitNotice](https://github.com/e-wrks/cod-effects/blob/61565fe63ad3257947abc0a9c816c441b680ffa6/papers/examples/CommitNotice.cod)
exercises two replacements when compiled with the variant that rebinds
the recipient. The compiler itself replaces an array while checking
`cap Mail {}`. The program replaces a String while registering callbacks.
Both follow [CoD v0.7.3 binding, access and placement](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Storage.md#binding-access-and-placement)
and [backing movement](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Regions.md#graph-edges-and-backing-movement).

In `NameResolution.bind_caps`, `caps.heads = heads` must leave the array
header locator that `complete_cap` will read. With a received word record,
save the record locator before preparing the replacement. Resolve the
field for the store after preparation. In the lexical span, store the
new array's offset directly and deliver the same selection as the
expression result. The booter's [adapt_array_field at 0fce719](https://github.com/e-wrks/cod-seed/blob/0fce7196e962dba6cd028c9f9ae96ae70a1b3fcb/booter/cod/object/ModuleLowering.cod#L7192-L7215)
still converts through an address for required arrays. Migrate the
readers and writers together, removing that conversion and the fixed
managed array fallback. Preserve the packed graph edge encoding.

For `ref recipient:const String in G`, the procedure can rebind its
own slot and can only read the target. When entry supplies a locator,
use the same convention on the next assignment and on every read.
Writing through the incoming offset would neither rebind the formal
nor preserve the caller's blank. A saved selection keeps the earlier
target. Installation into a writable text field is a separate operation.

### Other lexical suppliers

The guard in `ParserStorage.caller_default_return` borrows a pattern
variable named `body`. It is a copy of a NodeId in the arm's lexical
storage. The surrounding `body` receives an independent UInt64. See
[case heads and control](https://github.com/e-wrks/cod-lang/blob/v0.7.2/spec/Source.md#case-heads-and-control).
Keep the lexical layout of a copied product. Capture all fields before
reserving for a lent copy, since that reservation can move the subject.
Stored references keep their selected targets. Use the saved subject
again if the guard declines.

An owner binding can also cross a synchronous callback boundary.
[BorrowedTrace](../workloads/level-2/container-membership/BorrowedTrace.cod)
uses the same trace inside the visitor and in the caller's cleanup.
The outline captures the owner view and selects the backing once on entry.
A temporary created by the enclosing procedure has no value in the
outline's own native frame. The booter must bind all captured slots
in the entry block before branching to choose regional or lexical backing.
Use the same checked word position or array placement in
[scoped](../booter/cod/object/ScopedObjectPlan.cod) and
[`here`](../booter/cod/object/HereObjectPlan.cod) capture planning.
Derive the slot and owner entries together even when the only use is
a direct read. Reuse the existing owner imports and slot relays.

In [Lexical](../workloads/level-2/loan-forwarding/Lexical.cod) move the
growth step into a procedure that calls the supplied body. Registration
then precedes the move. The seed passes the address of the supplying
activation's **offset slot** for a live scalar binding. A fixed selection
can carry just its locator. Both use the captured owner to resolve each
access. A second entry after the first rebinds output must observe the
replacement. The earlier saved selection keeps its original target.
See CoD v0.7.2 [Direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.7.2/spec/Calls.md#direct-lexical-access)
and [Graph edges and backing movement](https://github.com/e-wrks/cod-lang/blob/v0.7.2/spec/Regions.md#graph-edges-and-backing-movement)
for the two-entry control in [regional.py](../workloads/level-2/loan-forwarding/regional.py).

A regional scalar constructed with `make UInt64 in r { … }` uses the
extent allocator. The checked placement of r establishes which owner
can resolve the offset. An allocator on its own cannot establish that
fact. Keep both local bindings relative to r even after a call returns.
When the procedure taking the supplied body also takes a word under P,
preserve its target under P as well. HereReenter reads 59 through that
formal after growth while the captured output under O still selects 41.
The same allocation in this caller does not equate the two roles in
other calls. The seed applies this route to scalar loans on ordinary
void procedures with here parameters. Native and delayed entries retain
their separate conventions.

A local copy of a product input can outlive a move before an imported
supplier runs. In [HereRecord](../workloads/level-2/loan-forwarding/HereRecord.cod)
the caller owns the Box. The borrowed input and its copy use separate
offset slots under G. The seed propagates the established regional input
to the local copy. For a checked word record the booter includes the target owner
in the capture layout. The outline reads the offset through the same
backing as the enclosing call. Use the supplied span anchor for a
locally placed product and the established owner view for an input. Passing the
result on to read needs the usual argument conversion exactly once.

At c4029fe the checked successor failed even on a declaration check
of `42;`. In `PackageGraphPaths.read_installed_bundled_module`, inputs
already contained the locator of packages. Treating it as an address
in the path_key body subtracted the base again. The resulting store
in retain_bundled_module failed. HereRecord also checks the independent
seed error where a copied address survived until growth. Its tag must
read 17 and the original array must receive 42 after the move.

The incoming case alone misses `ModuleGraph`'s binding_workspace.
The supplier makes this record beside its arrays and lends it in
with_source. [HereSpan](../workloads/level-2/loan-forwarding/HereSpan.cod)
puts a Box beside an independently lent word. Without the word the
reduced caller could pass on fixed storage. With it, the booter must
forward the Box to a callee which grows the same backing before
accessing the array field. The argument uses the checked capture's
slot when the name in the supplied body has no placement of its own.
Reading the tag in that body alone misses this forwarding step. The seed still has fixed lexical storage
in this case.

In LexicalReturn, the growth array has a known scalar layout and a local
fill. Place it in the same span as the words even when the caller never
borrows an element. Check actual movement as well as the three values.
Allocating this array separately produced all three expected values
without exercising resolution after a move.

The seed can reuse the region controller in the owner's storage slot
for references proved to target that region. A construction binder has
that slot only during construction. The cleanup record carries custody
separately. For a projection through a stored region root, capture the
controller when the selection succeeds. Each copy takes the target
offset under that same captured owner. A new selection under a new
installation has its own owner. A saved symbol binding by itself proves
neither regional storage nor an existential result opening.

## From selection to use

1. **Establish the operation.** The booter checks the binding, target owner,
   access and result mode. The seed retains the facts it needs to translate
   trusted inputs. A [builtin indexed read](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/libraries/Collections.md#indexed-storage-and-traversal)
   can lend an element. A method returning an independent value supplies
   no loan into its receiver.
2. **Select once.** Evaluate a field receiver or array and index in the
   specified order. Keep earlier selections live across later operands and
   perform the required bounds check. For an indexed borrow, derive the
   element locator using the actual layout. A bits transfer to a value
   binding takes a snapshot instead.
3. **Retain a slot or a target.** A [declared place alias](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#declared-place-aliases)
   follows rebinding of its slot. A prepared target preserves the original
   selection. Pass a borrowed argument or result with its [complete locator](#layout-belongs-to-the-selected-target)
   intact. For captures, preserve whichever slot or selection the operation
   promises. Keep a [borrowed result](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#scalar-result-reception)
   live through cleanup and publish only on successful delivery.
4. **Resolve at access.** Obtain the current base through the owner and
   resolve the saved locator with the required layout and extent. Keep the
   owner's anchor outside movable storage. Growth can change the base while
   preserving offsets. Consuming replacement requires a separate ownership
   check and cannot redirect a loan into the replacement.

## Implementation map

The [47b5362 baseline](https://github.com/e-wrks/cod-seed/blob/47b5362961be71025755dbc3dc0d28f429e4940a/workloads/level-2/loan-forwarding/README.md#prepared-loans-across-growth)
exposed a seed failure on the later read of `output` even when the pending
write succeeded. The paths below show how [256bf8a](https://github.com/e-wrks/cod-seed/commit/256bf8a55fca7c6700eb4980c76acac509d315c6)
handles this case and where the broader change remains open.

| Stage | Where to look | Review point |
| --- | --- | --- |
| Seed binding analysis | [Target owner](https://github.com/e-wrks/cod-seed/blob/256bf8a55fca7c6700eb4980c76acac509d315c6/seed/lang_checked_program.hh#L581-L603) and [scalar formals](https://github.com/e-wrks/cod-seed/blob/256bf8a55fca7c6700eb4980c76acac509d315c6/seed/lang_seed_bodies.hh#L2897-L2908) | A rebindable scalar formal keeps its regional owner. Exposing a caller's slot is a separate operation. |
| Seed LLVM emission | [Binding alternatives](https://github.com/e-wrks/cod-seed/blob/256bf8a55fca7c6700eb4980c76acac509d315c6/seed/lang_llvm.hh#L170-L208), [slot creation](https://github.com/e-wrks/cod-seed/blob/256bf8a55fca7c6700eb4980c76acac509d315c6/seed/lang_llvm.hh#L8510-L8517) and [owner lookup](https://github.com/e-wrks/cod-seed/blob/256bf8a55fca7c6700eb4980c76acac509d315c6/seed/lang_llvm.hh#L331-L370) | `FormalOwner` selects a common entry in `owner_identities_`. Each formal keeps its own offset. `shared_slot` concerns an alias of a binding slot. |
| Seed controller sharing | [Controller lookup](../seed/lang_llvm.hh) and [SavedRoot](../workloads/level-2/loan-forwarding/SavedRoot.cod) | `BoundController` reuses the owned region slot in RebindSaved. Its row no longer allocates a second controller. Two symbol installations in SavedRoot establish two owner slots. The two selections sharing the outer owner and the independent inner selection use three offsets. |
| Seed lexical placement | [Span planning](../seed/lang_lexical_spans.hh) and [argument preparation](../seed/lang_llvm.hh) | `prepare_scalar_frames` follows the incoming owner roles for ordinary named scalar loans. A local indexed loan uses the offset from `select_indexed_place`. Each local value selected for backing reserves its own aligned extent when its declaration runs. |
| Seed delivery | [Assignment emission](../seed/lang_llvm.hh) | `AssignmentDestination` distinguishes a saved target locator, an index selection, a graph field and a binding slot. Resolving a backed scalar consults its current owner. This also distinguishes a prepared destination from a receiving item that still needs evaluation. |
| Booter operand checking | [Builtin array indexing](https://github.com/e-wrks/cod-seed/blob/256bf8a55fca7c6700eb4980c76acac509d315c6/booter/cod/semantics/OperandChecking.cod#L24177-L24209) | The direct UInt64 case carries the array owner, selection and readonly facts. Its width check leaves UInt8 and UInt32 elements outside this path. |
| Booter lexical placement | [Word positions](../booter/cod/object/LexicalSpanPlan.cod) and [argument preparation](../booter/cod/object/ModuleLowering.cod) | `LocalWord` reserves the value in the caller's span. `WordReference` records a slot's target owner. `IncomingWordOwner` identifies the formal whose ordinary view supplies the backing. The call forwards that view, including the anchor, independently of the offsets. |
| Booter lowering | [Formal owner lookup](https://github.com/e-wrks/cod-seed/blob/256bf8a55fca7c6700eb4980c76acac509d315c6/booter/cod/object/ModuleLowering.cod#L9094-L9119) and [scalar access](https://github.com/e-wrks/cod-seed/blob/256bf8a55fca7c6700eb4980c76acac509d315c6/booter/cod/object/ModuleLowering.cod#L12453-L12468) | A formal can supply shared resolution state. Trace the saved word through the controller lookup at its next use. |

For this change the seed passed the three rebinding cases below, including
forced moves. In the unoptimized output for RebindSaved, the seed uses one
incoming A for `output`, `spare` and the saved binding, with independent
offsets. These results cover the seed’s regional scalar path. The checked
examples on the baseline booters provide separate controls.

On Linux, [Lexical](../workloads/level-2/loan-forwarding/Lexical.cod)
gives the callee two offsets and a common caller anchor. The callee keeps
a third offset for the saved selection. After a forced move the rebound and
saved targets read 59 and 41. The caller reads 41 and 59. Forwarding through
a second procedure preserves the same result. [Counts](../workloads/level-2/array-element-loan/Counts.cod)
uses a span in an ordinary local procedure. The growth variant still gives
9, 41 and 17. [LexicalReturn](../workloads/level-2/argument-defaults/LexicalReturn.cod)
observes 41 through the direct, reordered and forwarded loans after movement.
The caller can also retain a reference before the lending call, change that
selection to a third local at 83 or clear a pointer. Keep the third value
in the same backing even when the call never takes that word as an argument.
The trusted links and first booter cover these ordinary word cases.

The checked lowering of `update` has three inputs. The first and last
carry the word locators and the middle input supplies the shared view.
Supplying the second word from a distinct regional owner instead gives four
inputs. The lexical caller reserves two 8-byte aligned words. On both paths
the callee's local slots are private to that activation.

The booter follows a local braced product or an imported untagged
`ConstructBits` recipe through reference copies. The local construction
site supplies the extent. Each `WordRecord` carries the target role.
Ordinary inline and writable product formals that receive locators
use that role on entry and when forwarding to another call.
[ImportedWhole and ImportedField](../workloads/level-2/loan-forwarding/README.md#a-loan-of-a-field)
distinguish a borrow first made in the callee from one also retained
in the caller. C storage and tagged constructions have separate rules.

A lent product from a case value receipt uses `LocalProduct` in the
booter. The receipt supplies the lexical word extent. A name read
resolves that receipt's locator. Value-only receipts keep their
independent snapshots. [CaseBody](../workloads/level-2/loan-forwarding/CaseBody.cod)
exercises the two uses of `body` and the declined guard.
In `ModuleGraph.complete_graph_profile` a single `pending` receipt holds
both source positions. A loan of either inline field requires placing
the whole snapshot. Apply the field displacement at selection and lend
each target under its respective role. The read of a reference stored
in a field would require separate proof of its target.

In the seed, `ImportedWhole` exposed a missing demand. The caller
only lends a whole product and a separate scalar. It used a direct
record even though the scalar already had a span. In `InsideFill` a
retained field in the
caller had already placed the product. The direct field address passed
to `fill` then failed as soon as growth moved the backing.

Follow the checked product inputs of each owner back to every supplying
construction. Two helpers supplied by the same construction must also
agree. Plan the connected roles for that product together. Commit trial
frame changes only when the suppliers all have a compatible placement.
A separate incoming array need not participate. Keep the agreement
checks at emission for both the whole argument and the projected word.
Mixed uses outside the supported plan still require separate migration.
The seed still retains direct storage in some of those cases. In particular the
multi-owner predicate `optional_syntax_link` is outside the scoped
scalar entry plan. Inspect unoptimized output before claiming backed
transport for a particular caller.

The seed's ordinary scalar path covers named lexical values lent to
procedures and corresponding forwards. Its array path needs a complete
placement plan for the scope. Mixed or unresolved incoming conventions,
dynamic owner receptions and addressable captures still need separate
coverage. Host support for growing lexical spans is Linux only.
The seed still has a [direct address alternative](https://github.com/e-wrks/cod-seed/blob/256bf8a55fca7c6700eb4980c76acac509d315c6/seed/lang_llvm.hh#L8549-L8568)
for some inputs. The booter's generic path still admits direct lexical
addresses. Sharing A in this example settles only the regional formal case.
The [seed’s lexical span planner](https://github.com/e-wrks/cod-seed/blob/256bf8a55fca7c6700eb4980c76acac509d315c6/seed/lang_lexical_spans.hh#L390-L447)
restricts the call shapes it handles. The [booter’s original span planning](https://github.com/e-wrks/cod-seed/blob/256bf8a55fca7c6700eb4980c76acac509d315c6/booter/cod/object/ModuleLowering.cod#L17290-L17303)
required here outcomes or a C entry. Ordinary word loans now use their
own checked placement facts. Keep the separate [native checks](NativeBoundary.md)
for C entries and callback lifetimes.

## Words entering a generic method

`ModuleGraph.enter_required_calls` lends its UInt64 parameter and then
locals to a deque. The booter receives all inputs before reserving a cell
in the callee's span for a lent value parameter. The initial copy, every
write and every loan use that cell. The caller retains its own value.

A checked whole required scalar input (UInt64, UInt32, UInt8 or bool)
carries the owner role of its formal. The generic entry establishes the backing handle once at the
role's receiving formal. View word zero selects layout. Word one carries
an allocation grant only where required. Word two can supply the lexical
span even to a borrowing call without that grant. Forward the original
locator on a matching nested call or return. Resolve it against the current
backing to read the payload. In `prepare_link` the word belongs to I, even
when the allocation under O happens to grow that same backing.

The [public vector](../workloads/level-2/vector-public-growth.cod)
borrows a lexical UInt8 for `grow_filled` under F. O owns the replacement
array. A full lexical word must be resolved and read under F before
filling byte elements under O. The same distinction applies to the
value lent for indexed transfer. Record the whole input's required
extent from the checked scalar role, then select the actual access
width from its layout. An eight-byte extent cannot establish the role.

In `SourceContracts.propagate_function_effect` the same stack receives
the range index `at` and the named word `caller`. Lending the latter
can select a span for both calls. For a checked UInt64 loan under that
local span, evaluate the temporary once and reserve an aligned eight-byte
cell during argument preparation. Pass the locator into I. That cell
survives the call and its cleanup. The deque copies its value into O.
[LentRange](../workloads/level-2/loan-forwarding/LentRange.cod) checks
both pushes and an empty pop. This costs one cell per reached temporary
until the span closes. The generic temporary marker alone also covers
Rune and numeric receivers and cannot establish this convention.

The lexical generic product path still allocates an independent
`lexical_extent`. The [detached item rule](https://github.com/e-wrks/cod-lang/blob/v0.7.2/spec/libraries/Collections.md#detached-deque-items-and-vector-slot-loans)
keeps the selected slot alive. The checked return in `finish_pop` projects
`item.value` inline. The direct nested return in `pop_back` inherits that
source from the completed specialization. A null branch contributes no
target. The method entry retains this fact across modules. Keep the fixed
projection through a local pointer and the case receipt. Converting it to
a span offset would lose the item. Allocating another cell would change
the target. A whole input returned by `lend` in the same owner instead
keeps its own locator. See [the callers](../workloads/level-2/loan-forwarding/README.md#lending-an-independent-parameter).

Migrating these lexical products requires construction, stored edges,
field access and returned projections to agree at every supplier. That
work remains open. A mixed result without a single proved convention or
an onward loan of a detached item to an entry expecting a span offset
needs a located stop. Regional generic products keep the existing layout
and controller. The seed's fixed lexical cases give behavioral evidence
only.

### Unfinished migration

Retained absolute addresses of managed targets are defects under the
[preparation rule](#no-early-address-preparation). Migrate each producer
and its consumers together under the [pre-2.0 rule](#managed-targets-before-cod-20).

* At [053dbcc](https://github.com/e-wrks/cod-seed/commit/053dbcc7f5cab6cf05d3f868bcfabc9193c93b90)
  the seed-generated SharedLoan printed `3141 3141 2 2` after observed
  moves at both regional widths. Both booters gave `3141 3141 41 41`.
  The seed passed the old address of `first` alongside the correct owner.
  Subtracting the current base in `borrow` lost the selection and both
  nullable calls took the null arm. Both booters generated programs that
  crashed after movement in `read(left.x, grow(anchor.x))` with a required
  UInt8 field. With x values 2 and 3, `read` computes ten times its first
  input plus the second. Moving a different owner restored **23** on the
  first booter.
  Cover narrow fields, nullable inputs and calls with a supplied body
  through the same preparation and entry decisions.
* Connect generic product allocation and initialization to all readers
  of stored edges and returned fields. Before inheriting a nested result
  from a whole input, establish that the actual at the call uses that
  input's convention. In the first booter at [1817cd2](https://github.com/e-wrks/cod-seed/commit/1817cd2e645a59562b3a23627aaa47433be8dbe0),
  changing the return in `finish_pop` to `lend(item.value)` with the
  generic helper from Detached stops at the pop during instantiation.
  That result covers refusal only.
* Keep the seed's multi-owner value functions separate. Widening
  product placement demand across those roles stopped translation of
  `read_procedure_symbol` at `sites.input_tail` in the call to
  `optional_syntax_link`. Not all suppliers agreed on the field's
  representation. The current single-owner function route leaves that
  connected set open.
* Prepared single-brace supplier calls and deferred blocks need
  separate coverage. The first must retain the earlier locator. The
  second must read the live slot. At 481d380 the seed loses the first
  through a lexical move and the second through a regional move.
  Imported cleanup and materializing a captured scalar in the booter
  have separate compiler limits.
* The seed still uses fixed lexical storage for some case receipts,
  product arrays and mixed supplier sets. Keep the actual supplier
  component together when converting these. An observed move elsewhere
  in the same activation does not prove that a particular target moved.
* Keep unproved incoming, captured and dynamically received bindings
  visible until each has a checked association with its target owner.
  Native handles and static image data keep their separate conventions.

### Indexed row follow-up

[NativeRow](../workloads/level-2/array-size-iteration/NativeRow.cod)
at [3c5ff6c](https://github.com/e-wrks/cod-seed/commit/3c5ff6c3cccfe1e04d28e2dd7e812cba966c7e09)
exercises an immediate C field read when the caller and callee use the
same moving representation. At 3d7bd2b, dropping the sibling Growth
could leave a caller reading a replacement offset as an address. The
checked successor hit the same mismatch on the second failing generic
demand. Its return recovery array starts empty and is replaced through
the caller’s slot.

[Recovery](../workloads/level-2/array-element-loan/Recovery.cod) exercises
both the header and a later row transfer. For initialized lexical sum and
C record arrays, the booter establishes the [backing](#managed-array-storage)
at construction. The supplying activation owns the slot through replacement.
The callee installs another offset under that same owner. This placement
does not establish the ordinary product loan convention for a sum or C row.

The index operation checks the coordinate once. Immediate sum inspection
resolves the full row for tag and payload. For a direct indexed bits
replacement on a moving lexical array, retain the relative position until
the input and any independent snapshot complete. A call in that input can
relocate the array. Resolve the full destination just before copying, using
the checked C byte stride or the lexical row extent in words.

The [scalar element decision](ArrayIteration.md#index-types-and-element-representation)
also supplies a checked position for a saved scalar loan. For initialized
lexical product arrays, start in the same backing as the sum and C arrays
above. An unrelated word loan must have no effect on their placement.

For a local reference to an indexed CoD row or an inline scalar field,
keep the selected position in the binding and the physical extent under
the row's owner in the word plan. Reuse the checked position request
before taking a field displacement. A CoD lexical field starts at a word
offset and occupies a word. Convert the displacement to bytes once. A C
field uses its ABI byte displacement and scalar width. The planner
checks the owner of the receiver. Only the scalar kind and field layout
reach the field extent calculation. A whole CoD row uses its checked
word stride. Neither calculation can inspect the index type.

[SavedField](../workloads/level-2/array-element-loan/SavedField.cod)
reads the alias after a write through the original row. The reverse write
must preserve both adjacent fields and the next row. A transfer through
the saved name selects the offset before its input and resolves it for
the store after successful evaluation. An augmented transfer also needs
the immediate earlier read. Under [CoD v0.7.3, selecting the operation](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Transfer.md#selecting-the-operation)
the transfer result observes the original destination.
[SavedDestination](../workloads/level-2/array-element-loan/SavedDestination.cod)
rebinds the name while preparing the input. A directly borrowed result
and a copy of that loan retain the pre-input position even when the next
allocation moves the backing again. A grouped read keeps the value.

[ReadonlyField](../workloads/level-2/array-element-loan/ReadonlyField.cod)
expects 59 twice. A direct reference keeps the field's readonly access
and observes writes through another spelling. Grouping the scalar or
receiving a value keeps the independent 41.

**Forwarding a field.** An ordinary lexical scalar formal operates on a
whole word. Passing the saved four-byte C field to it let a write of 73
erase the following byte, 19. A read could include that byte too. Keep
the declared C layout alongside the array's element identity through
construction, formals, supplied bodies and field projections. Recording
it only during native emission left declaration and provider checks
unable to recognize the narrow field. Check the projected layout at
loan binding and check the saved extent before
forwarding an existing offset. Reject an incompatible loan at the use.
The ordinary CoD word, a full-width C field and an independent value
keep their existing call routes. A regional formal uses the regional
layout at access.

### Saved projection receipt

In the [receipt checks](../workloads/level-2/array-element-loan/receipt.py)
the trusted seed used to keep a pointer to the second regional row.
Copying it preserved the same obsolete pointer after growth. For a
regional inline scalar or bits product, take the selected position from
the existing indexed operation. An inline field carries its displacement
under that same owner. Use the existing prepared loan for receipt and
copy its position to each local reference slot. The checked slot type
determines how many bytes to resolve. The field selection needs no
named intermediate row. A stored edge is a different operation.

At both regional pointer widths, the saved row, its copy and the
selected field observe the later write of 59. Writing 23 through the
selection changes the original and preserves the neighboring fields
and the next row. The lexical seed controls still use fixed storage.

For the booter, a lexical pointer receiving an indexed scalar field
takes the same `SavedIndexed` owner and physical extent as the required
loan. The checked projection supplies the placement to the local slot.
A pointer can then be cleared or rebound to another proved position.
Zero in this slot denotes absence. Copying a pointer copies its current
position, so clearing the original leaves the copy unchanged. Check
access, owner and layout before rebinding. An explicit byte cell needs
a byte access even when the owner's ordinary scalar cells use words.
A word load of a C byte field also read the following fields.

Save the subject position before testing the first arm. A present
reference pattern inherits that position and its extent. Reuse the
saved subject if a guard grows the backing and declines, as required by
[CoD v0.7.3 case heads and control](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Source.md#case-heads-and-control).
Resolve at access and preserve the checked `NullPointerException` for
a possibly absent dereference. The lexical probes cover CoD and C
fields of type UInt8, UInt32 and UInt64. They distinguish a live read
of 59 followed by a write of 73 from an absent arm that leaves 59.

**Still open.** The seed uses fixed storage in the lexical controls.
Keep the remaining placement and forwarding migration in both compilers
separate from the local booter path. The checked drivers still refuse whole
C rows at emission and a second whole CoD row binding from a saved row
at checking. Forwarding a saved whole row remains incomplete. The local pointer
path does not establish general optional regional receipt, capture,
or selection through a conditional or a rebind expression. Rebinding
from a separate lexical value cell can still stop in lowering.

### Saved field expressions

In [SavedField](../workloads/level-2/array-element-loan/expressions.py),
`const ref alias = spare = chosen` receives the position installed in
`spare`. It still selects that field when both names later change.
A conditional returning either name takes the position from the
reached arm. A grouped value keeps its independent contents. Follow
[CoD v0.7.3 binding, access and placement](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Storage.md#binding-access-and-placement).

For trusted regional scalar receipt, request a position for the
checked selection with one actual owner. The existing block and
conditional code evaluates preceding statements and joins the offsets
of continuing arms. The rebind uses the live `ReferenceSlot` for
its destination and returns the same `TargetLocator` it received.
Each locator retains its actual owner binding, position and physical
extent. The binding supplies the regional controller for access.
Only the offset varies in the emitted conditional join.
Keep independent values on the ordinary projection. Resolve the loan
on use through its owner's current backing. At both regional widths,
the reached field observes 59 or 41 and receives 23 after a move.
The lexical seed evidence uses fixed storage.

The checked plan must also keep the actual physical extent. In the
C UInt8 control, a word store of 23 used to clear the following 19,
7 and 41 even without growth. Carry the proved layout with the common
owner through receipt. A departing arm supplies no position.

In the booter, the existing arm merge checks the nominal type, access,
layout and owner. For a direct receiving loan, the position plan reads
the already selected tail of each continuing block. It records the
physical extent for the arm and the conditional. Only the reached
tail supplies an offset. A compatible lexical word input must have a
proved word slot under that owner. Matching scalar types alone cannot
establish that a packed byte field is a word. Check the result extent
against each continuing producer before delivery. A rebind copies one
position to the slot and to the receiving expression. A later name
change cannot redirect the resulting loan.

The booter stores the physical scalar layout in `SavedIndexed`
alongside the target owner. Its table position identifies the offset
source. The byte, four-byte and word alternatives determine the range
to resolve and the load and store instructions. `SavedRow` carries a
whole row's byte extent separately. Direct indexed fields and names
in either arm use the same placement proof. One arm can return
without producing a position. The receiving expression never reads
the other arm to reconstruct the chosen field.

For a borrowed [case result](../workloads/level-2/array-element-loan/case_results.py),
apply [CoD v0.7.3 case heads and control](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Source.md#case-heads-and-control).
On the eight-row C example, packing a byte through a word store
changed the next three observations from 19, 7 and 41 to zeros.
Movement is a separate test of whether the offset survived.

In the booter, the arm's checked link names the case. A continuing
body uses the same tail proof as a conditional. A value-producing
break names its target through the existing exit chain. A return
supplies no position. Require each emitted producer to agree with
the borrowed result's owner and physical layout. A direct indexed
field still needs its displacement when it supplies a break operand.
Evaluate only the reached selection and keep that offset through
cleanup, even if a finalizer changes the original reference slot.

In the trusted translator an arm can supply a present scalar loan
bound before the arm, or an inline field of an indexed bits row
under a previously bound array. Check readiness and the common
owner. Join the regional positions on the existing case edges.
The fixed lexical controls establish only the observed selection
and layout. The seed still excludes a break carrying a value and
refuses a retained field without the required lifetime evidence.

Keep live captures, place aliases and
general combinations with unproved suppliers separate. They still
need their own [layout migration](#layout-belongs-to-the-selected-target).

### Nested branch results

**Implemented for the [nested scalar clients](../workloads/level-2/array-element-loan/nested.py).**
The receiving use requests a [borrowed branch result](Results.md#borrowed-branch-results).
Each continuing producer must supply its own proof even when no sibling
has a saved position. Grouping still requests an independent read.

* **Booter.** The existing [reverse result-use walk](../booter/cod/semantics/OperandChecking.cod)
  marks retained delivery separately from the direct reference input
  used in indexed selection. It follows continuing block tails, both
  conditional arms, case bodies, matching value breaks, protected bodies
  and handlers. Guards and cleanup do not supply normal results.
  [Position planning](../booter/cod/object/LexicalSpanPlan.cod) uses the
  completed child selection as an input to its enclosing arm. The site
  and its `SavedIndexed` evidence provide the selected offset source,
  actual owner and layout. [Arm delivery](../booter/cod/object/ModuleLowering.cod)
  checks compatibility at each contributing exit. A missing proof for
  a requested backed scalar stops lowering at that producer.
* **Trusted seed.** [Case completion and scalar joins](../seed/lang_seed_bodies.hh)
  keep the contributing bindings in the current activation, including
  the supplying array for an inline indexed field. The latest ordinal
  bounds lifetime against each enclosing arm's `first_local`. An inner
  selection of an outer pattern local cannot outlive the outer arm.
  [Frame completion](../seed/lang_lexical_spans.hh) needs every supplier
  to agree on placement. An incomplete set, a mix of backed and fixed
  targets or distinct backing roles cannot establish a shared slot
  convention. Existing fixed lexical row clients require evidence of
  their array construction. The planner and emitter share the completed
  allocation choice. An existing span position takes precedence. A
  replacement without proved placement invalidates the original fixed
  evidence. The fixed lexical array controls remain in the [migration
  inventory](#unfinished-migration). A [TargetLocator](../seed/lang_llvm.hh)
  carries the selection through receipt. Only the reached offset
  enters the position join under the proved owner and scalar layout.

**Evidence at [6d2deaf](https://github.com/e-wrks/cod-seed/commit/6d2deaff102799f012151fb810360336eb9b9a2c).**
Use [sample and the two branch forms](../workloads/level-2/array-element-loan/case_results.py)
with `sample('C', 'UInt8', expr, True)`. For each outer and inner form
in `(SELECT, CHOICE)`, replace the outer `chosen` with the inner expression.
With a plain `spare` sibling both booters checked declarations but refused
bitcode. With a returning sibling or both arms nested, all four combinations
printed **59 7 23 0 0 0**. The nested case with a returning sibling used
an eight-byte store even without movement. In the same example, selecting
`rows[1].item` directly in the inner arm worked with small growth and
failed after a move. Check both the neighboring fields and actual movement.

The seed refused the outer case at its lifetime check. An outer `if`
with either inner form worked on regional CoD rows after a move at both
owner widths. Keep a value break in the seed outside this coverage.

### Receiving a branch into a reference

**Implemented for the proved scalar slots.** For [initialization and rebinding](Results.md#reference-initialization-and-rebinding),
use the same [branch result](#nested-branch-results) to supply a managed
target. The destination is a `ReferenceSlot`. Its input must be a
`TargetLocator` carrying the actual owner binding, relative byte offset
source and physical layout together. Keep the selection independent of
later changes to the supplying slot.

* In the booter, request the position for the checked right operand of
  a rebind just as for a borrowed initializer. The direct index marker
  alone misses a branch. Use the existing arm and break delivery through
  protected bodies and handlers. Keep the typed selection across cleanup.
* In the seed, reuse [scalar selection](../seed/lang_llvm.hh) for a
  statement rebind as well as a received rebind result. Join the offsets
  directly under the proved owner and layout. In both compilers, use the
  actual placement of a lexical word even when no array shares its scope.

[CleanupJoin](../workloads/level-2/array-element-loan/CleanupJoin.cod)
checks the old destination during cleanup and the new selection on
success. The protected body or reached handler saves its position before
cleanup can move the backing or rebind the supplying name. A superseding
departure skips the update. A retained assignment result still denotes
the target just stored, with the destination's access. This applies to
both a discarded rebind and one whose result is received separately.

An incoming `UInt64` needs a proved `WordReference` for the same role.
Its lexical and regional alternatives share an extent. Resolution uses
the owner view selected on entry. Width alone cannot establish backing.
The [tests](../workloads/level-2/array-element-loan/nested.py) distinguish
lexical word cells, lexical C byte fields, incoming roles and moved
regional seed fields. The seed still requires a payload-free case break.
General regional mutable field receipt and other incoming widths remain
separate migration work.

**Evidence at [6d2deaf](https://github.com/e-wrks/cod-seed/commit/6d2deaff102799f012151fb810360336eb9b9a2c).**
In the C byte sample above, use either `SELECT` or `CHOICE` directly.
Both booters emitted the initializer but stopped at the branch during
emission for the existing slot. Receiving the branch in `const ref held`
first and then assigning `alias = held` gave **59 7 23 19 7 41** after a move.

For a word array containing 11, 41 and 73, bind `alias`, `chosen` and
`spare` to those elements in order. In the reached arm of
`alias = case flag of { … }`, execute `try { break chosen } finally { … }`.
Move the backing in cleanup, rebind `chosen` to `spare`, then print
`alias` and 83. Expect **11 83**. After the assignment, redirect both
source names to row 0, write 59 to row 1, print `alias`, write 23 through
it and print all three rows. Expect **59 11 23 73**. Both booters accepted
the direct assignment but failed after the move. The generated code
saved an address before cleanup and subtracted the new base afterward.
The intermediate binding preserved the full trace. Replacing the print
of 83 with `return` gave only **11**.

The seed showed the reverse difference with three lexical `UInt64`
cells. Select between two named loans with `if` or `case`, then grow the
backing. A fresh binding saved an address and lost its target on movement.
Rebinding a slot initially bound to the third cell saved an offset and
kept the selection. Check both consumers of the shared branch result.

## Reviewing a change

Start with the existing results from the [array](../workloads/level-2/array-element-loan/README.md) and
[forwarding](../workloads/level-2/loan-forwarding/README.md#prepared-loans-across-growth)
drivers for the revision and compiler stage being reviewed. Their movement
observer distinguishes relocation from growth that leaves the base unchanged.
If a specific question remains, run the smallest case that can settle it.

| Caller | Distinguishing observation |
| --- | --- |
| [Counts](../workloads/level-2/array-element-loan/Counts.cod) | A write through the array gives the loan 9. A write through the loan gives the array 41. The snapshot stays 17. Changing the index or replacing the array binding must preserve the selection. A readonly target must remain readonly. |
| [RebindInput, RebindRead and RebindSaved](../workloads/level-2/loan-forwarding/regional.py) | RebindInput writes 41 to rank and reads 29 through the new binding. RebindRead removes the pending write, so rank stays 17 and the read still yields 29. RebindSaved retains the original rank separately and reads 41 through that loan after success. |
| [Prepared](../workloads/level-2/loan-forwarding/Prepared.cod) | The [deferred call](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#deferred-registration-and-execution) saves 17 and borrows a field later set to 47. Expect **9 17 47**. A block preparing both arguments at exit gives **9 47 47**. |
| [ReturnedLoans](../workloads/level-2/argument-defaults/ReturnedLoans.cod) | Forwarding and argument reordering preserve the first input's owner. The live targets observe 41 after growth and the absent pointer remains null. |

Inspect the lowering or unoptimized IR as well. For `output` and `spare`,
trace both locators to the same A and verify that changing one slot leaves
the earlier selection intact. Compare with a caller supplying distinct
owners and with a caller lending a lexical target through a callee's slot.
The [native callback example](../workloads/level-2/native-lexical-word-roundtrip.cod)
exercises lexical allocation across a C call. Check ordinary CoD forwarding
separately.

Correct output alone cannot show whether the compiler allocated redundant
owner state or relied on a later optimizer to remove it.
