# Knowhow declarations

## Syntax

Run `cod-booter --run workloads/level-2/knowhow/__main__.cod` from the checkout. The driver calls the booter's source reader with two independent examples at each owner width.

- `41` twice checks two adjacent bodyless requirements on a single line, a separate ordinary promise and an applied constraint in a function's `where`. The identifier `knowhow_more` remains usable.
- `42` twice checks a conditional implementation with a nominal upper bound and a concrete function body. The body is a syntax sample only.

The same block syntax serves a new head and a fulfillment. Distinguishing them requires [module selection](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Modules.md#selecting-knowhow-implementations). This driver inspects the syntax supplied to [constraint checking](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Calls.md#knowhow-constraints-and-free-operations). It does not select or invoke an implementation.

## Vocabulary and free families

Use `--check-declarations` and `--run` on `Client.cod` and `ByValue.cod` with each of `--ptr-bits 32` and `--ptr-bits 64`.

- `Vocabulary.cod` declares the [ordering vocabulary](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/libraries/Ordering.md). `Renamed.cod` imports and re-exports both heads and the directional operation under new names.
- `Bounds.cod` shares one type parameter across two operations. Each signature declares its own owner S. Both use a renamed result type imported after the block. A doclet and a comment start the second operation without a separator. The opening module doclet precedes an empty default group, so clients select the exports explicitly.
- `Client.cod` selects these exports and prints `41` for the signed Ordering check. It needs no implementation or executable entry for the requirements.
- `ByValue.cod` checks a standalone vocabulary with only a value parameter and result. This exercises declaration storage without the extra space used for reference arguments.

Both modes should reject each of these files at binding.

| Source | Rejection |
| --- | --- |
| DuplicateBinder, DuplicateOp | Repeated head parameter or required family |
| MissingType, LooseOwner | Unbound type or an owner introduced only by another signature |
| NotType | A knowhow head in the result type position |
| Collision, Reverse | An ordinary definition and required family claim the same name, in either order |
| MissingBare | Selecting only the head does not introduce its operation as a bare name |

## Concrete implementations

A shipping module compares a parcel's weight with a warehouse limit. The two record types come from `Dimensions.cod`. The operation required by `CrossComparable[Parcel,Limit]` accepts independently owned inputs and returns the vocabulary's nominal `Ordering`. The [knowhow contract](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Calls.md#knowhow-constraints-and-free-operations) permits either a function or a procedure under this procedure ceiling.

Check these modules with `--check-declarations` and `--run` at both widths. Successful checks produce no output. No comparison should run at module startup.

- `CheckExports.cod` selects the fulfilled families from `ParcelOrder.cod` and `Both.cod`. The latter supplies the bounds operations in reverse order. Its opening group selects the head and upper. The repeated default mark on upper coalesces. Removing the separate selection of lower must leave its re-export unbound. See [publication prefixes and module defaults](https://github.com/e-wrks/cod-lang/blob/464f11b0d7d3a595d862b875749f4cf6bd5dc0c6/spec/Modules.md#publication-prefixes-and-module-defaults) and [module and definition doclets](https://github.com/e-wrks/cod-lang/blob/464f11b0d7d3a595d862b875749f4cf6bd5dc0c6/spec/Source.md#module-and-definition-doclets).
- `Aliased.cod` selects the head after the implementation, renames it and the result enum, and reverses the declaration order of two independent owner roles.
- `LocalEffect.cod` supplies a scalar symbol before calling a helper that requires it. `Ambient.cod` must fail because that incoming requirement survives without the installation.

Other rejections isolate each contract check.

| Source | Rejection |
| --- | --- |
| UsingOnly | The head was selected without extension permission |
| Repeat, Missing | One bound supplied twice or the other omitted |
| WrongKind | A procedure supplied for a function requirement |
| SameOwner | An implementation demands a shared owner |
| WrongEnum | A second nominal enum with the same cases and backing |
| BadFunc | The function body calls a procedure |

These checks cover declaration, body checking and export. Selecting an implementation for an invocation is a separate check.

## Direct operation calls

Run the following entries with both `--check-declarations` and `--run`, at
`--ptr-bits 32` and `--ptr-bits 64`. Each output number occupies one line.
The [selected implementation](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Modules.md#selecting-knowhow-implementations)
compares parcel grams with the warehouse limit. The case arms translate
`LT`, `EQ` and `GT` to 41, 42 and 43.

| Entry | Observation |
| --- | --- |
| Direct | A function uses the selected head and operation with separate 32-bit and 64-bit owners. Weights 2, 3 and 4 against 3 give 41, 42 and 43. |
| NoHead | Selecting just the fulfilled operation gives the same answers. |
| Together | The renamed façade and the original head select the same block. Both inputs share one owner. Equality gives 42 twice. |
| Inverse | Several supplies both directions. Reading the limit first gives 43, 42 and 41. |
| NoDemand | Two implementations coexist without a call. No output. |

The following entries fail in both modes.

| Entry | Reason |
| --- | --- |
| HeadOnly | Selecting only the head introduces no bare operation. |
| Unfilled | The vocabulary operation has no implementation in this client. The private selections in NoDemand stay there. |
| Backward | The selected block accepts only parcel first. |
| Ambiguous, AmbiguousReverse | Both blocks match. Reversing the selection order or requiring a function cannot break the tie. |
| ProcInFunc | The uniquely selected procedure cannot run in the calling function. |

These are direct, positional calls with two nominal record inputs.
The named constraint on a generic forwarder requires selection of a fulfilled
head. A single fulfilled operation supplies evidence for its own direct calls.

## Explicit cross-type equality

Use both commands and widths above for these two direct calls. Each prints
`0`, `1`, `0` on separate lines. The local [equality vocabulary](seals/Equality.cod)
exercises the explicit implementation rule in [Ordering § Cross-type equality](https://github.com/e-wrks/cod-lang/blob/ad6d3dbe81b3d374f0057580393b5783e4c341d6/spec/libraries/Ordering.md#cross-type-equality).
It has no relationship to the bundled comparison head.

- `seals/Scan.cod` selects just the operation as `matches` and the two seal types.
  Scans 16, 17 and 18 in a 32-bit owner are compared with seal 17 in a 64-bit
  manifest. Each record contains only a serial number.
- `seals/AtLimit.cod` compares parcel weights 2, 3 and 4 with a limit of 3.
  Both records have nullable links. The implementation exports the operation
  inside the block and keeps the enriched head private.

## Author-declared relations

Run `bash workloads/level-2/knowhow/relations/check.sh build/bin/cod-booter`
and repeat with `build/checked/bin/cod-booter`. The drivers exercise
[Calls § Knowhow relations](https://github.com/e-wrks/cod-lang/blob/f5ef0d1/spec/Calls.md#knowhow-relations)
and [Modules § Publishing knowhow relations](https://github.com/e-wrks/cod-lang/blob/f5ef0d1/spec/Modules.md#publishing-knowhow-relations).

Two plants scan serial 17. [Vendor](relations/Vendor.cod) reduces a
same-type match to SameSeal. Without a plant policy it compares the two
serials. [Direct](relations/Direct.cod) and the constrained
[Scans](relations/Scans.cod) print the plants 3 and 7 once each and then 41.
[Override](relations/Override.cod) selects the plant policy and prints
just 0. The test removes each relation in turn, renames the operations
through a façade and checks the two loans in different owners.
[Failure](relations/Failure.cod) keeps its pending result on a failed
read. A 23 records cleanup of each entered read.

[Paired](relations/Paired.cod) maps two operations in reverse declaration
order. Swapping just the targets changes [Map](relations/Map.cod) from 41
to 0. The same edit on the second of two reductions tests composition.
A missing target, a [cycle](relations/Loop.cod) and an
[implementation wholly covered by a reduction](relations/Covered.cod)
must reject without a call. The separate [Flag](relations/Flag.cod)
uses the selected comparison in a predicate with no Eq dependency.
Changing LT to GT changes 11 and 41 to 11 and 0. The test also moves
an incoming scalar requirement from the comparison to its caller.

The bundled [ordering rules](https://github.com/e-wrks/cod-lang/blob/f5ef0d1/spec/libraries/Ordering.md#relations-between-the-four-heads)
cover both coincident and distinct inputs to the same generic helper.
[Same](relations/Same.cod) expects exact String comparison and
[Folded](relations/Folded.cod) expects the explicitly selected nominal
key policy. The independent [CrossEq](../nominal-brands/Relation.cod)
has no such relation. In the bundled family a mixed Code,String
implementation still serves that call, but Code,Code goes to Eq first.

Run `bash workloads/level-2/knowhow/relations/seed.sh` for seed coverage.
It supplies separators in private copies of older inputs and isolates
the direct call in Ordered. With the bundled predicate it prints
41, 42 and 43. Changing only EQ to GT in a private copy of the library
changes the last two answers to 91 and 92.

The booter profile covers one or two type binders in order, including
a repeated pair reduced to one binder. It checks complete maps of
readonly binary operations, a predicate comparing a selected result
with an imported enum member, and equality of two UInt64 projections.
Other body shapes and patterns remain compiler limits. The trusted
seed reads the declarations and translates the comparison predicate
needed for bootstrap. Reached diagonal reductions and vendor projection
bodies remain outside its translation profile.

## Equality from a selected comparison

`seals/Ordered.cod` requires the bundled ordering vocabulary with `CrossEq`.
It selects the comparison head under a rename and calls the standard
`cross_eq` as `matches`. The separately stored Boolean must agree with an
ordinary `cross_cmp` on the same two records. Expect `41`, `42`, `43` for
less, equal and greater at each width. Selecting only `cross_cmp` leaves
the comparison head unavailable to derive equality.

The same scans reach `Matching.matches` through two wrappers in
[MatchOrder.cod](seals/MatchOrder.cod). The first forwards a selected
`CrossEq[A,B]`. The second carries its chosen `CrossComparable[A,B]`
into the equality demand. Each wrapper must return the same Boolean as
the direct call. A mismatch prints `93` or `94` instead of the order marker.

## Constrained declarations

The [generic definition](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Calls.md#knowhow-constraints-and-free-operations)
binds its operation in the vocabulary's interpretation. Check each entry with
`--check-declarations` and `--run` at both widths.

- Compare, Relative, ForwardConstraint and Constant load silently. The first
  two bind the head and family under their original and renamed spellings.
  ForwardConstraint imports Compare. Constant declares the same requirement
  even though its body returns 7.
- BadArity supplies one type argument to a two-parameter head. NotHead uses
  the enum in the head position. Unbound mentions an undeclared type
  parameter. NoFamily omits the operation used in the body. Each rejects at
  the offending name.

These files check definition and signature publication without a concrete
implementation in scope. Instantiating a constrained caller is a separate
compiler step.

## Selecting the implementation for a generic call

[Selecting knowhow implementations](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Modules.md#selecting-knowhow-implementations)
applies even to Constant. Its body never calls a comparison. Run these
entries with the same two modes at both widths.

- Demand selects the fulfilled head directly and by its renamed façade.
  These paths supply one implementation. Both operands belong to the same
  shipment. Hosted output is 7 twice.
- OnlyOperation selects the fulfilled operation alone. BareHead also
  selects the vocabulary head. Both lack a selected implementation for
  the generic requirement at the call to compare_pair.
- TiedHead selects two implementations. The call is ambiguous even in a
  function where only one body would be callable.
- TwoNeeds declares two directional requirements. TwoConstraints reaches
  the current one-requirement specialization limit at the call. Neither
  declaration requires an implementation until use.

## Calling the operation in a generic body

DirectRenamed selects only the fulfilled head through Facade. Relative
binds its own renamed operation and returns the nominal Ordering as a
case subject. The parcel and limit live in separate 32-bit and 64-bit
owners. Check and run at both widths. Expect 41, 42 and 43.

ProcPair selects a procedure under the vocabulary's proc ceiling. The
generic function cannot call this implementation. SwapPair instantiates
Swapped, which sends the limit first to the selected parcel-first block.
Both reject at the generic call. The current diagnostic reports failure
to prove the generic body.

## Forwarding across module worlds

Check and run Worlds and WorldsReverse at both widths. Each prints 43
once. WorldsReverse prepares Pack first. Both policies use the same
ForwardConstraint and Compare definitions, the same two record types
and the same 2 g parcel and 3 g limit.

- Weigh selects the net policy through a renamed head. Its private
  cross_cmp would return EQ. The forwarded comparison must produce LT
  or the driver returns 1.
- Pack selects OtherPolicy. It reserves 2 g of the allowance for
  packaging. The parcel exceeds the remaining 1 g, so GT yields 43.

ForwardOnly selects just the operation. It fails to supply the declared
head. SwappedUse and ReverseUse select Several, which offers both
directions. SwappedForward exchanges the operands. ReverseForward keeps
the operands in order but calls a child requiring the reverse direction.
Both fail at specialization. The forwarder must carry the implementation
it received through its constraint.

The checked path covers one requirement and two nominal loans forwarded
between published generic definitions with the same ordered substitution.

## Rune ordering

Use the same declaration and hosted commands at both widths. The local
[implementation](RuneOrder.cod) supplies the functional [Unicode scalar
order](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/libraries/Ordering.md#natural-and-cross-type-order)
under the procedure ceiling. Only this module uses the text storage
primitive. The clients select the ordinary free family or the enriched
head.

- PairOrder reads two String cursors with 32/64 and 64/32 owners. Each
  trial prints `41 43 41 43 41 43 42 42` on separate lines. The first six
  results check adjacent pairs in both directions for U+0000, ·, 界 and 🚀.
  The two equalities use one cursor twice and two annotated literals.
- RuneEffects prints `1 2 43`, then `1 44`, then `1 2 44`. Each reached
  cursor read prints its own marker. The empty input raises a bounds
  error. A failing first read skips the second.
- GenericRunes selects Comparable and prints `41 42 43` through the
  generic function in CompareRune. RuneOperationOnly can call cmp
  directly but fails at compare_items for lack of the head.
- WrongOrder rejects UInt32 in the second position even when its code
  equals the first Rune's scalar value.

## Required readonly members

Run the two checked commands at both widths on [capabilities/Client.cod](capabilities/Client.cod).
It prints 41 and 42 for each warehouse. Label implements the short
[Hashable requirement](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/libraries/Collections.md#hashable-keys)
through a renamed and re-exported type. Limit implements Capacity's
requirement with a named readonly owner. Both calls use the concrete
record's own method. Unhashed can declare conformance before any code
demands its hash.

The [abstract declarations](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/Storage.md#named-library-capabilities)
in Hashable and Capacity also check and run alone with no output.
MissingExport tries to select a bare hash. Duplicate repeats a requirement
and Concrete puts one on a record. Allocating asks for a writable owner.
All four reject. This declaration profile covers a local abstract type
and a readonly function with zero explicit arguments and a UInt64 result.

## Demanding a member through a nominal bound

Use the same commands on the clients in `capabilities/`. The rules for
[calling a required method](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/Storage.md#named-library-capabilities)
apply to the concrete type in the caller's selected interpretation.

- BoundClient prints 41 and 42 at each width. The generic hash_of calls
  the Label method. The constant admit accepts Unhashed because it
  declares conformance and admit never calls hash.
- LookalikeUse fails at admit even though its Label implements a method
  named hash. The note gives the bound's written name Key and the full
  defining path ending in `Hashable.cod::Hashable`.
- SerialFirst and BatchFirst each print 41 and 43 at each width. They
  use the same Stamp, field values and imported hash_of. Each user
  selects one extension. Swapping preparation order preserves the result.
- Both rejects the two incompatible extensions together before a call.
  BaseAfter prepares the serial client before a client with just the base
  type and a free hash. That second call still fails with a note naming
  the required `.hash()` method.

These examples check one direct bound on an imported record passed by
readonly loan. They exercise selection independently of a hash table.

## Comparing parcel weight with a bounded rule

In [Rank](Rank.cod), the rule is the second formal and its
type is the only type parameter. The ordinary function reads the rule's
capacity once and compares the parcel weight with it. The result is the
vocabulary's [Ordering](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/libraries/Ordering.md#natural-and-cross-type-order).

- RankUse prints 41 twice. Both loans come from the same region.
- RankOwners compares 2, 3 and 4 grams against a 3-gram limit. It prints
  41, 42 and 43 for LT, EQ and GT with a 32-bit shipping region and a
  64-bit warehouse, then repeats with the widths exchanged. Two regional
  links precede the parcel's weight so its offset depends on the owner.

## Declaring a conditional comparison

[Conditional](Conditional.cod) implements the vocabulary for a Parcel
and any rule satisfying Capacity. The block declares R once. Both its
head and the operation's second formal use that same parameter. The
operation uses Rank's ordinary comparison body. [RuleView](RuleView.cod)
re-exports the head and the operation under different names.

[NarrowRule](NarrowRule.cod) must fail at the operation. A body that
only accepts Limit cannot fulfill a promise for every conforming R.
See [knowhow constraints and free operations](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Calls.md#knowhow-constraints-and-free-operations).

[ConditionalOwners](ConditionalOwners.cod) imports only the operation
as `compare_weight` via RuleView. It prints 41, 42 and 43 twice with
the same inputs as RankOwners. Its module has no direct generic call
to establish the private implementation's type arguments. Selecting a
fulfilled operation retains its implementation for direct calls under
[the module selection rules](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Modules.md#selecting-knowhow-implementations).

## Forwarding the conditional comparison

[WeightLimitFirst](WeightLimitFirst.cod) and
[RemainingCapacityFirst](RemainingCapacityFirst.cod) import the same
clients in opposite orders. Both should print 41, 43, 41, 43. Each pair
uses opposite owner widths for the parcel and the service. The second
pair exchanges those widths.

Both clients select only the renamed head from RuleView. They pass
the same 2-gram parcel weight and the same [Service](capabilities/Service.cod)
type through [forward](ForwardConstraint.cod) and [compare_pair](Compare.cod).
The selected conditional block is identical. The public member
`grams_allowed()` reads either the 3-gram limit or the 1 gram still
available. A specialization reused across these two views would lose
that distinction even in the outer function that only forwards.

[WithoutCapacityMethod](WithoutCapacityMethod.cod) imports the
weight-limit client first, then tries to forward with the base Service
alone. Check the error at `forward(parcel, rule)` and its
`required method .grams_allowed()` note. The base type satisfies
Capacity, but the client's extension is absent from this module.

## Declaring builtin conformances

[BuiltinKeys](capabilities/BuiltinKeys.cod) names three existing builtin
types before the import of the abstract type. None of these declarations
introduces a record or a constructor. [BuiltinClient](capabilities/BuiltinClient.cod)
selects String and renames UInt32 and UInt64. Check declarations and run
at both widths. The text length and integer conversion print 2 and 7.
This checks binding and selection. It does not demand a hash method.

See [abstract types and data declarations](https://github.com/e-wrks/cod-lang/blob/v0.3.0/design/DomainLanguageDesign.md#abstract-types-and-data-declarations)
and [Hashable keys](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/libraries/Collections.md#hashable-keys).

### Direct builtin members

[HashClient](capabilities/HashClient.cod) selects the three public views
from [containers/interfaces](../../../booter/library/containers/interfaces/__modu__.cod). The client borrows the
two integers and uses immutable text literals. At both widths it prints
4294967295, 9223372036854775809, 8696 and 1132807. The last two are the
current byte hashes of `A1` and `A\u{0}1`. The final 10 and 99 show that
the receiver expression runs once before its method reads the temporary.
These hash values describe the bundled implementation.

[WidthClient](capabilities/WidthClient.cod) selects the same UInt32 view
directly and through a rename. For the integer 7, the two deliberately
different methods print 64 then 32. The visible free function would
return 87. [MissingView](capabilities/MissingView.cod) selects UInt32
alone and must fail at the UInt64 call. [Conflict](capabilities/Conflict.cod)
must reject two different UInt32 methods at composition, with both
origins, even without a call. Check declarations and hosted execution.

See [named dotted calls](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/Calls.md#named-dotted-calls).

### Colliding String keys

[HashCollision](capabilities/HashCollision.cod) checks the same operation
through the [containers entry](../../../booter/library/containers/__modu__.cod)
and exercises both `dict` and `hash_set`. With the current byte hash,
`A\u{0}BAA1ri1AL` and `A\u{0}AWVN1AKXA` have the same full hash.
The spellings differ only after the zero byte. Removing the first leaves
the second reachable beyond the deleted bucket. Updating that entry
changes 23 to 29 without adding a key. Reinserting the first and adding
a third grows both tables. Both original keys remain present and the
updated price survives. Expect 41 twice at each compiler width.

The [index](../../../booter/library/containers/HashIndex.cod) uses
the key operations selected at construction. String compares all bytes
on a hash match. The [stock scanner](../bin-keys/README.md#selection-and-retention)
also exercises two equality choices for the same branded key type.
The hash algorithm and bucket layout are private.

### A helper selects its bound

[HashOf](capabilities/HashOf.cod) selects `Hashable` as `Key` from `containers`.
[OnlyHelper](capabilities/OnlyHelper.cod) selects just `hash_of`. With
each input owner width the four results are 8696, 1132807, 4294967295
and 9223372036854775809. The second input lives in the trial region.
[Mixed](capabilities/Mixed.cod) adds the unrelated Numbers view of
UInt64. For the same 7, the helper gives 7 and the dotted call gives 64.

[Incomplete](capabilities/Incomplete.cod) distinguishes declaring a
relation from implementing a required member. Run the following checks
with both pointer widths in declaration and hosted modes.

- [Admit](capabilities/Admit.cod) returns 42. UInt64 satisfies Digest and
  the generic body uses no method.
- [MissingMember](capabilities/MissingMember.cod) needs the missing
  `.hash()` on UInt64. The caller's separate Numbers view cannot supply
  that operation to this bound.
- [MissingRelation](capabilities/MissingRelation.cod) has a UInt32 method
  but lacks the relation. Even the constant body rejects. The diagnostic
  names the alias Capability and its origin in Incomplete.cod.

This compiler profile reads builtin relations and public receiver views
from the module defining the abstraction. These clients exercise the
[Hashable selection rule](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/libraries/Collections.md#selecting-key-operations)
in independent modules.

## Readonly procedures and the current writer

The [rendering rules](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/libraries/String.md#building-and-rendering) give display and diagnostic output separate nominal requirements. The modules under `rendering/` use the bundled String and UInt64 views for direct calls. The collectors select the builtin implementations through their respective constraints. A caller can select just `str` and `repr` for those collections.

Use `--check-declarations` and `--run` with both `--ptr-bits 32` and `--ptr-bits 64`.

| Entry | Observation |
| --- | --- |
| [Writers](rendering/Writers.cod) | The renamed builder accepts both pieces through `writeUtf8`. Nested `emit` calls write 界 to the inner builder, restore the outer writer and leave it with the eight bytes of `ab界界`. Expect 41. |
| [CollectText](rendering/CollectText.cod) | With only the two collectors selected from string, compare both renderings of 7, the three raw bytes of `a\0b`, its escaped representation and the quoted form of a quote followed by LF. Expect 41. |
| [CollectPosition](rendering/CollectPosition.cod) | A renamed SourcePosition displays as `<unknown>` only at (0,0). Its diagnostic always includes both fields. Expect 41 three times. |
| [ReportPath](rendering/ReportPath.cod) | Compare each full report, then read the caught exception's byte offset. Expect 3 for the separator after 图, 1 for the embedded NUL and 0 for the empty component. |
| [PreparedWrites](rendering/PreparedWrites.cod) | Expect 41 after comparing the argument trace `axzoaxcf` and receiver trace `x7xcf`. In each failing call, the indexed read writes x before it departs. The later argument and outer call are skipped, then the catch and finally write c and f. |
| Kinds | The concrete procedure prints 7. A function calls the effect-free implementation under the same procedure ceiling and returns 41. |
| Compare | The direct calls then the constrained calls each write decimal bytes 34, 10, 34, 92, 34, 92, 110, 34, 55. Each group contains the quote and LF, their quoted representation, then 7 without a newline. |
| Warm | Outer and inner writers receive 3 and 2 bytes. Both last bytes are 55. The inner call through Relay inherits the current writer. |
| Reuse | After Warm, print 41 and read length 1 and byte 55 from a fresh writer using the same specialization. |
| Unwind | An invalid indexed read after writing x leaves x in the inner writer. The catch and finally write c and f to the restored outer writer. Expect 2, 1, 99, 102, 120. |

Both modes reject `DirectInFunc` and `ProcInFunc` for attempting to use the concrete procedure inside a function. `UnrelatedUse` lacks the second nominal conformance despite an identical method spelling and an installed writer. `MissingDirect`, `Unsupplied` and `Across` leave the required writer unsupplied at the entry. The last case selects an implementation already used under an installation in another module.

### Observing writer growth and refusal

[Refusal](rendering/Refusal.cod) needs the optional Linux [growth observer](rendering/observe_growth.c). Run from the checkout root with a scratch directory in `stage`. The observer follows the first 16-byte buffer in each trial. It forces a different address or refuses the request for 32 bytes.

```sh
export PCL_WORKLOAD_CLANG="$PWD/.deps/llvm/bin/clang"
export GROWTH_OBJECT="$stage/observe_growth.o"
"$PCL_WORKLOAD_CLANG" -c workloads/level-2/knowhow/rendering/observe_growth.c -o "$GROWTH_OBJECT"
cat >"$stage/link-growth" <<'SH'
#!/bin/sh
exec "$PCL_WORKLOAD_CLANG" -Wl,--wrap=realloc,--wrap=free "$@" "$GROWTH_OBJECT"
SH
chmod +x "$stage/link-growth"
for width in 32 64; do
    CC="$stage/link-growth" build/checked/bin/cod-booter --ptr-bits "$width" --run \
        workloads/level-3/fixity-expressions/CheckRegionalText.cod
    CC="$stage/link-growth" REFUSE_APPEND=1 build/checked/bin/cod-booter --ptr-bits "$width" --run \
        workloads/level-2/knowhow/rendering/Refusal.cod
done
```

Each compiler width runs the self-append twice, once per region width. Each trial reports `moved buffer`, one `released buffer` and 1. For refusal expect `refused growth`, one `released buffer` and 41. The catch and finally write `cf` to the restored outer writer. The inner builder retains its original ten bytes.

### Caller-owned String results

[Copy](rendering/Copy.cod) isolates the nongeneric storage and writer operations used by the collectors. [CheckCopy](rendering/CheckCopy.cod) should print 41. Its first two results share the outer lexical lifetime. The third copy uses the inner full scope. The explicit `emit(inner)` sends the copy to the restored outer writer, giving hex `61 61 00 62 62` including the embedded zero.

[CopyFailure](rendering/CopyFailure.cod) and [ReportFailure](rendering/ReportFailure.cod) use a [Linux link observer](rendering/observe_copy.c) to refuse scratch creation, writing or freezing during the second collection. ReportFailure collects a caught path exception after a successful numeric collection. Run from the checkout root with a scratch directory in `stage`.

```sh
export PCL_WORKLOAD_CLANG="$PWD/.deps/llvm/bin/clang"
export COPY_OBJECT="$stage/observe_copy.o"
"$PCL_WORKLOAD_CLANG" -c workloads/level-2/knowhow/rendering/observe_copy.c -o "$COPY_OBJECT"
cat >"$stage/link-copy" <<'SH'
#!/bin/sh
exec "$PCL_WORKLOAD_CLANG" -Wl,--wrap=free,--wrap=cod_lang_builder_append_text \
    -Wl,--wrap=cod_lang_lexical_builder_create,--wrap=cod_lang_lexical_builder_finish "$@" "$COPY_OBJECT"
SH
chmod +x "$stage/link-copy"
for width in 32 64; do
    for name in CopyFailure ReportFailure; do
        client=workloads/level-2/knowhow/rendering/$name.cod
        CC="$stage/link-copy" build/checked/bin/cod-booter --ptr-bits "$width" --run "$client"
        CC="$stage/link-copy" REFUSE_WRITE=1 build/checked/bin/cod-booter --ptr-bits "$width" --run "$client"
        CC="$stage/link-copy" REFUSE_CREATE=1 build/checked/bin/cod-booter --ptr-bits "$width" --run "$client"
    done
done
```

Expect `refused freeze` or `refused write`, one `released scratch` and 41. For `refused creation` expect 41 with no scratch to release. The second result stays unpublished. The catch and finally write `cf` to the outer writer and the first result remains readable.

### Two pieces in a lexical builder

The [String building contract](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/design/StringBuilding.md) requires the four text pairings to observe their inputs at construction. These checks call `make StringBuilder(left, right)` directly. They isolate construction from selection of `(++)`.

* [Pairs](rendering/Pairs.cod) returns 41. It passes the same builder twice, includes a NUL and a multibyte scalar, then changes an input and one result independently.
* [MovingPair](rendering/MovingPair.cod) returns 41 twice. The right operand grows the owning region and changes the first field from `A1` to `b`. The result must contain `A1b`. Use the [movement observer](../../level-3/fixity-expressions/observe_move.c) as in the [stored field check](../borrowed-text-field/README.md) to see a move before each 41.
* [PairOrder](rendering/PairOrder.cod) prints `1 41`, `1 2 41`, then `1 2 4`. Each reached argument prints its position. A departure before either argument completes skips construction. The final successful call returns the UTF-8 byte count.

Use the growth observer above with [GrownBuilder](rendering/GrownBuilder.cod) and [RefusedPair](rendering/RefusedPair.cod). The former grows the first builder while evaluating the second operand. Expect a moved buffer, one release and 41. With `REFUSE_APPEND=1` the latter should report refused growth on the second piece, one release of the partial buffer and 41 from the handler.

[BuilderPairs](rendering/BuilderPairs.cod) gives the four functions separate names so the caller can test the lifetime of the result independently of overload selection. The result belongs to the full scope containing the call. Both clients should print 41.

* [OnlyJoin](rendering/OnlyJoin.cod) selects just the renamed function and freezes its result without selecting the builder type.
* [Join](rendering/Join.cod) passes one result straight into another call, uses the same input for both roles, mutates the input and one result, then checks every byte.

To check that the compiler respects the producer body, swap the two operands of the first construction in a disposable copy. The producer still type-checks. The current compiler cannot deliver that different body across the import and must diagnose the unsupported call. It must never silently return the original bytes.

[Concat](rendering/Concat.cod) selects only `(++)` from string. The function combines two Strings, widens a CString before a builder, joins two builders and appends a String to that result. Expect 41 after checking every byte of `2:1..2:1\0界`. The embedded zero must survive. The CString terminator must stay outside the range.

To check method selection, use a private copy of string and move the general procedure to the start of the family, keeping the export on its first declaration. Expect the same bytes. Reversing the first function’s two inputs in its construction should instead give a located limitation at the call. The other methods cannot replace that selected function.

### Display concatenation

[Preparing display operands](https://github.com/e-wrks/cod-lang/blob/ad6d3dbe81b3d374f0057580393b5783e4c341d6/design/StringBuilding.md#preparing-display-operands) describes the procedural overload of `(++)`. Run these with the booter at both pointer widths.

* [DisplayPair](rendering/DisplayPair.cod) imports only the operator from string. Expect 41 for `at 2:1 97/17 2:1`. The first call holds a loan of the live scalar across the update. Grouping the scalar copies its bits before the update. Both positions use the selected SourcePosition display method.
* [DisplayEffects](rendering/DisplayEffects.cod) checks `abx17ab17abcf` and prints 41. The operand calls write `ab` to the outer writer. The saved result reaches it after `x`, and the second result goes straight into emit. On the final attempt the right operand fails after writing `b`. Only the catch and finally writes follow.
* [DisplayFailure](rendering/DisplayFailure.cod) uses the same `link-copy` wrapper as CopyFailure. Run separately with `REFUSE_CREATE=1`, `REFUSE_WRITE=1` and `REFUSE_COPY=1`. Refusing scratch creation leaves nothing to release. Refusing the first write or the fourth builder creation (the caller’s copy) must release scratch once. Each run prints 41 after checking `cfab` in the outer writer, including the first result from before the failure.

The trusted seed can read the private piece writer family for bootstrap. Reaching that bounded overload set remains a located seed limitation. The booter checks the conditional display call and runs these clients.

## Readonly receipt renderer

[Price](rendering/Price.cod) declares display on the record and adds
diagnostic rendering in the same module under
[Modules § A type in the receiving module world](https://github.com/e-wrks/cod-lang/blob/97635958d5889efcb557427d57b345ae61f46c28/spec/Modules.md#a-type-in-the-receiving-module-world).
Both procedures use [short readonly receivers](https://github.com/e-wrks/cod-lang/blob/618ca6d22e9882f3108886ec8a249d868da716ee/spec/Calls.md#short-and-explicit-instance-receivers).
Run [CheckPrice](rendering/CheckPrice.cod) through declaration checking
and hosting at both widths. Expect 41 twice. The client imports Price
under an alias and uses the field type to interpret the bare amount.
Both `str` and the direct method under the installed writer must produce
all ten bytes of `4200 cents`. The same alias must also admit `repr`
and produce all 17 bytes of `Price(cents=4200)`.

Check the following changes independently.

- Remove just the diagnostic conformance. Keeping the method alone must
  leave `repr` without its required nominal bound.
- Replace the display head with
  `export proc (const Price in P).emitStr() -> void where [const owner P]`.
  Both receipts stay the same.
- Removing the caller's installation leaves the direct call without a
  writer. The collector only supplies its own call.
- The short receiver cannot write `self.cents` or rebind `self`.
  Changing just the procedure to a function fails on the writer use.
- Moving `const` after `proc` fails in both readers. The same applies to
  the function in [the stock key](../bin-keys/Bin.cod). An explicit
  receiver carries its access inside the parentheses.

## Rune scalar values

Run `RunePoints/__main__.cod` through the seed translator and the booter.
The readonly input loans project to `0`, `30028`, `128640` and `1114111` under
[Rune scalar values](https://github.com/e-wrks/cod-lang/blob/35dc8a1/spec/Storage.md#rune-scalar-values).
The final two lines are the single evaluation marker 17 and the value
128640 through transparent synonyms. Removing `:UInt32` from the
return or attempting to convert the number back
with `:Rune` must fail. `GenericRunes.cod` exercises the ordering operation
that compares those projections. Expect 41, 42 and 43.

## Same-type equality

Run [the checks](equality/check.sh) from the repository root with
`bash workloads/level-2/knowhow/equality/check.sh build/checked/bin/cod-booter`.
They cover both declaration checking and hosted execution. Regional
tests choose the affected owner widths inside the drivers.

[Same-type equality](https://github.com/e-wrks/cod-lang/blob/35dc8a1/spec/libraries/Ordering.md#same-type-equality)
uses the free operation in `cod/operators`. [Diff](equality/Diff.cod)
selects the head and operation and requires `Eq[T]`. [Standard](equality/Standard.cod)
selects only this helper. It compares UInt32, UInt64 and the two
[colliding strings](capabilities/HashCollision.cod), including bytes
after zero and an independent copy of each spelling.

- [Labels](equality/Labels.cod) selects the renamed comparison head
  without its free operation. The three answers for 2, 3 and 4 against
  3 are true, false and true. Selecting [only cmp](equality/OperationOnly.cod)
  leaves the requirement unfulfilled.
- [Records](equality/Records.cod) loads the modules in the other order.
  It compares lexical and regional labels with direct operators and
  [forwards](equality/Forward.cod) the selected comparison to Diff.
  [Runes](equality/Runes.cod) uses the same helper with the bundled order.
- [ProcLabels](equality/ProcLabels.cod) prints one 11 per comparison,
  then 41. Adding an [explicit equality](equality/Override.cod) leaves
  just 41. [BadKind](equality/BadKind.cod) attempts to use the procedure
  from a function and must reject at the call.
- [Stock scans](../bin-keys/README.md#selection-and-retention) distinguish
  direct comparisons from construction, and the stored operation from
  the one visible in a forwarding module. [Ordered](seals/Ordered.cod)
  retains the independent cross-type comparison.
