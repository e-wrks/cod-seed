# Forwarding a borrowed output

[Read](Read.cod) borrows a regional word holding 17. [Write](Write.cod)
passes that target on to a second procedure. Expect 41 with each store
width, including when neither owner role grants allocation authority.
Run from a built checkout with the default compiler pointer width.

```sh
bash workloads/level-2/loan-forwarding/check.sh build/checked/bin/cod-booter
```

The script checks declarations, emits providers and runs the clients.
For both owner permissions it compares imported, local and lexical
cases with a direct store and a relay. Neither an unused region nor an
unused product in the provider can change the result.

[Lexical](Lexical.cod) lends two variables in one activation to a
procedure with its own binding slots. A retained selection keeps the
first variable while rebinding selects the second. The cases in
[regional.py](regional.py) compare no growth, forced movement and a
forwarding procedure on Linux. Expect **59 41 41 59**. Inspect the
unoptimized translation for the separate offsets of `output`, `spare`
and `saved` and the single incoming owner of their targets. A caller
saving `rank` before the call reads 41 after movement. Rebinding that
selection to `first` gives 59. A pointer to `rank` stays present or,
if cleared, remains absent. In the pending transfer, the source rebinds
`output` and grows the caller's span before delivery. The callee reads
41 through the saved selection and 29 through the rebound one. Supplying
a separate regional target instead of the second lexical word needs two
incoming owner contexts.

[Move](Move.cod) passes two fields of one row under independent roles.
Allocation through V moves the backing before the write through A.
The observer must announce movement before each 41. When allocation
fails the output stays 17. Both neighbours must keep their values.

[BorrowedTrace](../container-membership/BorrowedTrace.cod) changes
the caller's trace in a direct or forwarded visit. The first price
returns out of the callback. Cleanup reports 12 exactly once before
the caller sees 41. [CatchTotal](../container-membership/CatchTotal.cod)
sums 2 and 3 in the handler's own slot. Returning a reference to
that slot as a caller-owned result must fail.

[Shared](../borrowed-text-field/Shared.cod) tests the same owner for a
record and its replacement spelling, in both formal orders. The saved
target stays readable after movement. The script also checks refusal
at the fresh String allocation, separate from refusal to grow an array.

See CoD v0.4.0 [direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#direct-lexical-access)
and [backing movement](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Regions.md#graph-edges-and-backing-movement).

## Saved words across calls

[LendFunction](LendFunction.cod) passes the same lexical word to a
function after saving another reference. Both reads must give **43**.
The driver also tests a procedure, a function returning the updated
value, and a relay. [PickWord](PickWord.cod) returns a regional word.
With growth before return or in deferred cleanup, expect **43 47**.
The callee writes 43 and the caller writes 47 through the receipt.

[SavedField](SavedField.cod) selects tag after a leading word. Its
nullable binding and the present arm must still select tag after growth.
Expect **17 42** with lead unchanged, or **91 17** for explicit null.
The driver varies binding mutability, captures a required reference in
a synchronous body, and checks the field-free nullable loan after a
rebind of the original formal. The lexical two-word Box moves in the
seed and stays fixed in the tested booter. A regional Box must move
at both pointer widths.

In the [Box with an array](HereRecord.cod), rebinding the loan from
tag to the indexed element gives **7 17 42**. The reverse gives
**17 42 7**. The first number is the saved target's value before
the write. The other two are tag and the element afterwards.

## A loan of a field

[WordRecord](WordRecord.cod) lends the whole record and a separate word.
It must print **41 17**. In FieldLoan, first instead selects `kind.x`.
After `inspect(kind)` it already reads 41. Force a move before calling
`next(first)`. Both paths to the field then read 17. The preceding word
in kind and the other instance retain 83, 31 and 89. FieldDirect passes
`kind.x` directly and FieldAlias selects through a copy of the record
reference. FieldRebind changes first to select the other field after
the move. It gives **41 17 83 17 89**.

[Kind](Kind.cod) defines the record and lends `item.x` inside `inspect`.
ImportedWhole passes only the record after lending an unrelated word.
The relay forwards the grouped record, preserving its original owner.
Expect **41 83 31 89**. ImportedField also holds a reference to the
field across one move, giving **17 17 83 31 89**. InsideFill moves
the backing before the first write, while the helper holds just the
borrowed field. Expect the same five words.

For a mixed supplier control, export `fill` in the generated Growing
module and add it to the client's import. After `assert inspect(kind)`,
add `assert fill(make UInt64 { 1:UInt64 })`. This second supplier falls
outside the seed's scalar loan plan. The seed currently stops at
`fill(item.x)` without publishing bitcode. Sending that field's old
address to a helper that can move it would lose the first write.

[CaseBody](CaseBody.cod) borrows an independent NodeId received in
a case arm. The guard reads the revision but declines on the sibling
flag. The next arm reads the original subject and returns **41**.
The unrelated lexical word keeps **17**.

See the [placement decision](../../../design/OwnerRelativeReferences.md#one-owner-with-several-kinds-of-storage)
and CoD v0.7.2 [Graph edges and backing movement](https://github.com/e-wrks/cod-lang/blob/v0.7.2/spec/Regions.md#graph-edges-and-backing-movement).

## Copied and constructed words

The [lexical caller](Lexical.cod) keeps an earlier target while rebinding
a formal. The variants in [regional.py](regional.py) require a real move.

* **AliasChain** passes rank through two successive copies. The result
  stays **59 41 41 59**.
* **MadeWord** gives first a fresh target with `make UInt64 { 29:UInt64 }`.
  **MadeMove** moves the backing in the initializer itself. Both must
  give the same four observations as AliasChain.
* **MadeRebind** saves first, binds first to a different word at 83,
  then calls update. The saved word stays 29, giving **59 41 29 41 59**.
* **HereAfter** and **HereDuring** move the backing before registration
  and between registration and callback entry respectively. Both read
  **59 59** in the callback and **41 41 59** afterwards.
* **HereReenter** starts with two distinct targets. The body prints
  **41 59**, rebinds output to spare, then prints **59 59** on reentry.
  The enclosing procedure sees **59** through output and **41** through
  saved. The caller still has its two separate words at **41 59**.

* **HereSaved** starts with output already rebound to spare. The body
  rebinds it to the saved target. The two entries give **59 59** then
  **41 59**. Reading saved and the caller's slots gives **41 41 59**.

These four suppliers run with lexical words and with two separately
constructed regional words at each regional width. Both reentry cases
also read trigger after growth and before calling the body.

## Mixed storage in one caller

[WordRecord](WordRecord.cod) reduces the two lends in the compiler's
`read_procedure_symbol`. A fixed record and a named word receive **41 17**.
[regional.py](regional.py) also lends an indexed word. When the helper takes
both under one role, the second write changes to 31. Check **41 31** in both
forms. Neither record is part of the array.

[SavedRoot](SavedRoot.cod) exercises the seed's scoped region symbol.
The inner installation reads 73. The saved outer selection and its copy
read 41 twice. Writing 53 through the first updates the second. This
checks separate receptions and shared targets without forcing a move.
The checked reader currently stops at the declaration of the symbol.

[CaseNested](CaseNested.cod) lends two different inline fields of a single
case receipt. A third loan grows the backing before either field is read.
Expect **41** from the first column and the second line. The seed retains
fixed storage for the receipt. Only the booter moves that selected product.

## Lending an independent parameter

[LentPair](LentPair.cod) writes a value parameter before lending it. Two
allocations move the booter's lexical backing. The callee reads **59** and
the caller keeps **41**. The trusted seed has fixed storage in this case.
[LentMove](LentMove.cod) saves a generic input result before growth and
writes through it afterwards. Expect **41 59** with one move in the booter.

[LentRange](LentRange.cod) pushes two range indices and a named local
on the same stack, as in `SourceContracts.propagate_function_effect`.
Lending the local activates a lexical span in the booter. Each index
must reach the method under that same convention. Expect **41 18 17**
and then an empty pop. A fourth item also prints 99.

[Detached](Detached.cod) follows the two kinds of loan in
`ModuleGraph.enter_required_calls`. The generic input result aliases the
parameter, giving **41 73** across a write. The deque copied the inputs
before either changed. Popping gives **0 41** and the third pop is absent.
Both detached slots survive, giving **59 41** after modifying only one.
The driver also keeps the first pointer in a local and puts the queue in
a separate region at each width with both inputs still lexical.

## Supplied bodies

[HereRecord](HereRecord.cod) saves a product input before a large allocation.
The [imported call](Invoke.cod) reads the tag and writes the first slot.
Expect **17 42** through one observed move with each regional pointer width
in regional.py. [HereSpan](HereSpan.cod) constructs the Box in the
supplying scope. Lending x makes this a moving lexical span on the
booter. The callee grows it before reading the tag. The seed still
uses fixed storage for this caller.

[CommitNotice](CommitNotice.cod) takes ownership of the batch from the
[paper example](https://github.com/e-wrks/cod-effects/blob/f5b52f3d1dfe5fa41ce143bcb632f3275b143aae/papers/examples/CommitNotice.cod).
Run `python3 -B workloads/level-2/loan-forwarding/entry.py` for both booters.
It compares the borrowed and owned calls, the release order, an unused
supplier and bounds failures during preparation, in the supplier and
after it returns. Each batch must be released once. The observer delegates
every release to the runtime. The seed does not translate this owning call.

### Synchronous capture

Run `python3 -B workloads/level-2/loan-forwarding/suppliers.py` after
selfcheck. Compare the same [invoke](Invoke.cod) beside its supplier,
selected directly and selected through a plain re-export. Two suppliers
of one definition must both read 17 or both write 41. Rebinding the
captured array must leave the supplier reading 41. Forwarding a callback
to a second procedure which invokes it twice gives **17 41 41**.

[HereSpan](HereSpan.cod) and [HereRecord](HereRecord.cod) must still
give **17 42**. Check the moves on both independent links. Compare a
bits-only Box beside the caller and in its own module, captured directly
or through a formal. In the full callback a prepared call saves 17,
a deferred block reads 41 and both drain before the supplier prints 73.
See [lowering checked operations](../../../design/ExecutionPreparation.md#lowering-checked-operations).

Readonly writes must fail in all five commands. The misplaced use from
[Guard](Guard.cod) must fail in executable modes. Standalone declaration
and provider checking still miss this initialization error. The seed
checks the prepared call through a named procedure. Nested callback
supply and deferred builtin print remain separate seed limits.

### Live bindings and saved selections

Run `python3 -B workloads/level-2/loan-forwarding/captures.py` after
selfcheck. [The clients](captures.py) use [CoD v0.7.3 direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Calls.md#direct-lexical-access).
The installed handler first sees 17 through its saved reference.
After a move, a rebind and two writes it sees 41. The current output
selects 59. Reading directly and through a helper gives 34 then 82.
Two recursive installations must restore 17 after the inner 29.

A synchronous body invoked twice sees 41 and 41, then 59 and 41.
Reading an eight-row array in an imported body gives 8 for its size
and 59 for the updated field, regardless of a second capture in the
same owner. Compare both orders and an intervening outline.
For the seed, distinguish the moved words from fixed lexical arrays.
The nested supplied body and capture of the mutable formal by the
installed handler are outside its supported subset.

## Rebinding an array field or a String formal

The [callback registration example](https://github.com/e-wrks/cod-effects/blob/61565fe63ad3257947abc0a9c816c441b680ffa6/papers/examples/CommitNotice.cod)
uses a new recipient each time. A variant rebinds a local formal to
each new String. Both programs must deliver Jo then Lin for factory
and inline registration. The shared selection delivers Lin twice.
Rolling back the last entry leaves one delivery. The second commit
delivers nothing. Expect **2 2 2 1 1 1** in either program.

Two smaller tests in [regional.py](regional.py) separate checking
the cap from executing the callback registration.

* [ReplaceRows](ReplaceRows.cod) replaces the array inside an
  [imported table](Table.cod), as the compiler does when checking
  `cap Mail {}`. A write through the field must reach the new array
  and the assignment result while the old array keeps 17. Expect
  **41 41 17**. The checked lexical case moves. The seed uses fixed
  lexical storage. Both exercise movement at both regional widths.
* [StringSlot](StringSlot.cod) checks the recipient, assignment result,
  earlier selection and caller's blank after movement at both regional
  widths. It prints **41** after checking the logged name. This is a
  booter test. The seed does not translate this String field initializer.

## Prepared loans across growth

[Prepared.cod](Prepared.cod) passes one field twice. The deferred call
saves 17 by value and retains the selected target for its second argument.
After growth and a write, the caller prints 9 and the call prints 17 and 47.
A later rebind to a different row containing 79 leaves the selection intact.
A deferred block reads both arguments at exit and gives **9 47 47**.

Run [regional.py](regional.py) after selfcheck. It links the seed and both
booters' bitcode with the existing movement observer, checks the full output
and counts the successful large moves. The clients change the region's
pointer width, keeping the compiler's lexical width fixed.

```sh
ulimit -c 0
ulimit -s 65536
python3 -B workloads/level-2/loan-forwarding/regional.py
```

* Growth in the third argument gives **17 17 12 9** for an immediate call
  and **9 17 47 12** for a deferred call. When growth also changes the
  field to 23, preparing the value first gives **17 23 12 9**. Writing
  the labelled growth argument first gives **23 23 12 9**. Failed
  argument preparation leaves the field at 17 and registers no call.
* The original Move, a forwarding helper and `output <- grow(last)`
  give **41 41 17 17** on all three drivers. The two successes each
  move the row once. Failed growth leaves 17. Writing through the
  record field and computing the input in a local first agree.
* When the input writes 23 before trying to grow, failure preserves
  that write. The two booters also check the augmented form, which
  saves 17 before the input runs and stores 58 on success. In PickOnce
  the destination prints 1 once before the input prints 2, including
  on failure.
* On the booters, `const ref viewed = output <- grow(last)` retains
  the [readonly result](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Transfer.md#selecting-the-operation)
  and sees a later 45. Parenthesizing the transfer saves 41 instead.
* RebindInput redirects the formal to the first field during input
  evaluation. The pending write still reaches rank and the next read
  sees 29 on all three drivers. RebindRead removes the pending write
  and keeps 17 in rank. RebindSaved checks a separately retained
  selection of rank after both the rebind and growth. It reads 41.
* The whole-row deferred call runs through both booters' bitcode commands.
  Their declaration and provider checks still report incomplete completion
  coverage for this form. The scalar case also runs declaration checking.

The governing CoD v0.7.1 rules are [binding, access and placement](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#binding-access-and-placement),
[argument binding and defaults](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#argument-binding-and-defaults),
[deferred registration and execution](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#deferred-registration-and-execution)
and [graph edges and backing movement](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#graph-edges-and-backing-movement).

### Supplier registration and narrow inputs

Run `python3 workloads/level-2/loan-forwarding/regional.py` from the built
tree. The script translates each trusted input separately and checks each
regular stage on its own clients. The linked movement observer forces
the affected region or span to change address. The tests follow CoD v0.7.3
[argument order](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Calls.md#argument-binding-and-defaults)
and [deferred registration](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/ResultsAndCleanup.md#deferred-registration-and-execution).

* [SmallField](SmallField.cod) selects the second field before another
  argument grows its owner. Expect 23, including reversed formal order.
  A write must reach x and leave the adjacent pad intact. Nullable
  receipt distinguishes 23 from 91. The callee-growth cases move after
  entry. [SharedLoan](../argument-defaults/SharedLoan.cod) exercises
  required and nullable results at both regional widths.
* [LentCapture](LentCapture.cod) reads 17 then 41 through the supplier's
  cell. A separate value captured before entry reads 17 twice.
  [SupplierCall](SupplierCall.cod) registers before rebinding and reads
  17 at drain. The corresponding block selects the replacement and reads
  59. Both leave the original cells at 17 and 59. Registering twice on
  opposite sides of the rebind drains 59 then 17. Editing the first cell
  after registration makes the prepared call read 18. The imported
  single-brace variants remain seed-only.
* [Prior](Prior.cod) checks a captured loan, a materialized 37, and an
  earlier capture of a value lent later in the same body.
  [Split](Split.cod) grows the region before reading the input to
  establish the second component of a view result. Expect 29 and 3.
* [Flags](Flags.cod) borrows the two Boolean cells of the compiler's
  `receipt_formal` call shape. After a move check true and false and
  read the neighboring element as 17. UInt8 and UInt32 variants
  check their maximum and 7 in separate cells of the same owner.
* [FieldFlag](FieldFlag.cod) lends the second of two adjacent Boolean
  fields through a relay. Check the neighbor and surrounding values
  after growth in the receiving call. Expect 17 29 41 after one move
  with either lexical storage or a region at either width.
* [Guard](Guard.cod) forwards an initialized reference from within
  the same branch, as when `ModuleGraph` supplies `binding_workspace`.
  Moving only the invocation outside the branch must leave the
  initialization diagnostic in executable lowering.
* The trusted translation of [LaterText](LaterText.cod) passes two
  String loans through [offer](Arms.cod). The first selection survives
  the second call's growth, giving 2 and 3. Checked nested text admission
  is a separate limit.

For each regular driver also run `--run` on [Plan](../cap-members/Plan.cod)
and [LineBytes](LineBytes.cod). Expect 1 8 7 2 8 7 and 2 0 2 3 11 17.
The byte reader publishes a two-byte span on success. A request for four
bytes consumes the three available bytes and leaves the old span intact.

## Regional scalar reservations

Run [reservation.py](reservation.py) against the seed, first booter and
checked successor from the build root.

```sh
python3 -B workloads/level-2/loan-forwarding/reservation.py
```

[Reservation.cod](Reservation.cod) grows the region between reserving a
scalar and storing 41. The linked movement observer checks that the large
allocation moved once. Compare a small array, growth before and after
construction, a helper and a finalizer. In either a local region or one
supplied through an owner formal the reference must still read 41.
A writable reference can then store 59. Rebinding and reading both the
result and the local gives 41 41. If the new initializer fails after
growth or the array exceeds capacity, the handler prints 91 and the
original binding still reads 17.

[Claim.cod](Claim.cod) offers a donor extent. A hit prints 71, followed
by the claim count 1 and the initialized value 41. Without a donor the
same method runs once and fresh storage gives 1 41. Run both with and
without growth, for UInt8 and UInt64 at 32 and 64 regional pointer bits.
Check the object and bitcode links separately. An intermediate rebind
still evaluates its input and commits the selection. Loading its unused
result could fault in the object even when optimization removed the
load in the bitcode link.

The explicit `noreuse` and direct lexical controls have separate storage
contracts. See [preserving the reservation](../../../design/BackingAndConstruction.md#preserve-the-reservation-through-initialization).
