# Borrow a stock scan as a bin code

[Storage, String-backed opaque brands](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/Storage.md#string-backed-opaque-brands)
defines the two explicit conversions. [AsciiKeys.cod](AsciiKeys.cod) uses
the [warehouse scanner’s ASCII rule](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/design/CollectionsAndBuiltinContainers.md#one-spelling-two-key-types).
The scanner borrows the original text, including every byte after a zero.
[Stock](Stock.cod) accepts the brand and converts it explicitly for the
ordinary String helpers. Its two borrowed results let a client select
the same text as a key or as a spelling.

Use `--check-declarations` and `--run` at the default compiler width. The
regional tests vary the width of the affected owner in the driver.

| Driver | Output | Observation |
| --- | --- | --- |
| [RoundTrip](RoundTrip.cod) | 41 twice | A forward synonym names the brand, whose backing is also a synonym. A second construction has identical bytes and a different target. The saved loan still selects the first after rebinding and growth. |
| [CheckLabels](CheckLabels.cod) | 12888, 103, 12888, 12888, 12888 | Stock hashes the spelling sent to `a`. Only the reversed positional call sends F there. |
| [CheckScan](CheckScan.cod) | 41 twice | A renamed imported brand round-trips. ASCII case folds through a zero byte, and Ä and ä stay distinct. The second operand replaces the field and grows the region. The first operand keeps the previous spelling. A later scalar operand grows the other region. The caught bounds failure leaves 120 in the result. |
| [ReadStock](ReadStock.cod) | 41 twice | The first key returned by stock keeps the scan’s original spelling as the other call replaces the field and grows the region. The renamed spelling function returns the same target before and after growth, including a three-byte input with a zero in the middle. |
| [HashScan](HashScan.cod) | 41 twice | The renamed brand’s own hash and the imported constrained helper agree. A1 and a1 give 12888 while String gives 8696 for A1. Direct and re-exported equality select the same method. Folding continues past an embedded zero and leaves Ä and ä distinct. |
| [CatchEq](CatchEq.cod) | 41 twice | Even two loans of the same key enter [the chosen comparison](FaultEq.cod). Its failing byte read reaches the catch and leaves the previous Boolean intact. |
| [Stored](Stored.cod) | 41, 41, 43, 43 twice | [Label](Label.cod) stores a code after a regional link. Both a writable loan and a direct update replace the field with `b` while a saved loan retains `A1`. An out-of-bounds read during replacement leaves the original field in place. |
| [FirstSpelling](FirstSpelling.cod) | 41 twice | The scanner releases its source, updates the value under another spelling and visits the retained keys. A callback departure leaves membership intact. A writable visit can change a value. |
| [Tombstones](Tombstones.cod) | 41 twice | Two distinct codes have the same full hash. The dictionary and set probe beyond a deleted entry and preserve both keys on growth. |
| [Managers](Managers.cod) | 41 twice | Rebinding the manager field affects later constructions. A new dictionary takes a released bucket extent from the second manager. |
| [GrowthLimit](GrowthLimit.cod) | 41 four times | The third insertion fails, then succeeds with eight more bytes, for each regional pointer width. |
| [FirstFolded](FirstFolded.cod), [FirstExact](FirstExact.cod) | 41 four times each | One generic probe sees two dictionaries with identical key types and different equality selections, in both call orders. |
| [FailedHash](FailedHash.cod) | 41 twice | Both fresh misses skip hashing. The first insertion reaches a failing hash and leaves the dictionary empty. |
| [FailedUpdate](FailedUpdate.cod) | 41 twice | A failing comparison preserves a pending Boolean and the previous entry through lookup, update and removal. |
| [EmptyTables](EmptyTables.cod) | 41 twice | Both stock tables and the String dictionary start empty. Stock re-exports the ordinary equality contribution for Bin. |
| [CheckQuery](CheckQuery.cod) | 41 twice | The [query helpers](KeyQuery.cod) infer K from the dictionary or set. The same input `A1` hashes to 12888 as Bin and 8696 as String with the selected implementations. |
| [CheckAdmission](CheckAdmission.cod) | 41 | The constructor and the nested query each constrain only their second type. Admitted declares Hashable and has no key operations. |
| [EntryKeys](EntryKeys.cod) | 41 twice | Two generic entries use different brands over separately allocated strings with the same three bytes. A third holds an independent String copy. Each fixed field and the earlier saved loan keep their selected targets after growth. |
| [ActiveCode](ActiveCode.cod) | 41 twice | Missing skips the payload. A failed guard on Located leads to a second arm that receives the key and the preceding count. The key still selects the original three bytes after growth. |
| [CStringCheck](CStringCheck.cod) | 41, 5 | The returned spelling’s embedded zero triggers the ordinary CString assertion failure. The other spelling occupies five bytes. |
| [Order](Order.cod) | 1, 41, 1, 2, 41, 1, 2, 42, 3, 43 | Each reached operand runs once. The first two identity tests depart at different inputs. The last byte lookup loses its second operand before entry and keeps 43. |

To force backing movement, link with the existing
[move observer](../../level-3/fixity-expressions/observe_move.c) and
`-Wl,--wrap=mremap`. Expect one movement marker before each 41 in
RoundTrip and ReadStock, two before each 41 in CheckScan and one before
every result in Stored, EntryKeys and ActiveCode.

Both commands must reject [OtherCode](OtherCode.cod) at the direct
conversion between brands, [Implicit](Implicit.cod) at the String
parameter, [NoTransfer](NoTransfer.cod) at the bits transfer and
[Escape](Escape.cod) at the return from a local region.

[Replica](Replica.cod) repeats the declaration from [Bin](Bin.cod) in a
separate module. Reject [OtherEntry](OtherEntry.cod) when `spelling`
receives a field of Replica’s brand. Reject [Mixed](Mixed.cod) on the second argument and
[WrongNominal](WrongNominal.cod) on the returned key. Reject
[WrongOwner](WrongOwner.cod) when the key borrows from a local region
and [Unconverted](Unconverted.cod) at the direct assertion to CString.

For a stored key, reject [RawInit](RawInit.cod) for initializing with
plain String, [ForeignWrite](ForeignWrite.cod) for assigning Replica’s
brand, [WriteOwner](WriteOwner.cod) for a different owner and
[ReadonlyWrite](ReadonlyWrite.cod) for a readonly record.

In a case arm, reject [CopyCode](CopyCode.cod) for receiving the key as
bits and [EscapeArm](EscapeArm.cod) for lending it beyond its region.

[Bin](Bin.cod) declares the brand’s [Hashable conformance](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/libraries/Collections.md#hashable-keys)
and implements its readonly member. The numeric expectations identify
these two implementations. Reject [BorrowedOwner](BorrowedOwner.cod) at
`clone(spelling)` because the short readonly receiver cannot grant
allocation through a loan of the spelling.

[Bin](Bin.cod) imports [Eq](https://github.com/e-wrks/cod-lang/blob/35dc8a1/spec/libraries/Ordering.md#same-type-equality)
from `cod/operators`. It publishes the head for constrained clients and
the scanner’s `(==)` method for direct comparisons. [Stock](Stock.cod)
re-exports both. [CheckPair](CheckPair.cod) selects only the enriched
head and checks `K <: Hashable, Eq[K]` on a single inferred K. It gives
41. [DirectOnly](DirectOnly.cod) gives 41 with the separate free
overload in [Standalone](Standalone.cod). Selecting that overload
alone leaves [StandaloneBound](StandaloneBound.cod) without an Eq
implementation. [TypeOnly](TypeOnly.cod) selects only the type and
the original vocabulary and must reject its comparison.

[Admission](Admission.cod) uses the [nominal capability rule](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/Storage.md#named-library-capabilities).
The constructor never reads a key. Reject [WrongKey](WrongKey.cod) at
`make Stub[Admitted,Bare]()` because the second type lacks the declared
relation. The note names both `KeyCap` and the original
`containers/interfaces/__modu__.cod::Hashable`.

[Checklist](Checklist.cod) projects `Stub[bool,K]` from `Checklist[K]`.
The nested call to `accepts` checks K even though its body returns true.
Reject [WrongProjection](WrongProjection.cod) at `check_key`. The list
itself has no bound and the outer call has only one type argument.
The current diagnostic identifies a generic instantiation limit.

[Selecting key operations](https://github.com/e-wrks/cod-lang/blob/35dc8a1/spec/libraries/Collections.md#selecting-key-operations)
requires a compatible hash and equality at each dictionary or hash set
construction. Reject [NoEquality](NoEquality.cod) at `make dict`. Reject
[ForeignEquality](ForeignEquality.cod) at `make hash_set` even though
[the other scanner](ReplicaEquality.cod) compares codes with the same
name, representation and folding rule.

[OperationOnly](OperationOnly.cod) selects a real operator and must
still reject construction. [ProcKey](ProcKey.cod) has a procedure
comparison which cannot serve a function caller. Reject
[Ambiguous](Ambiguous.cod) even with an available comparison, and
[AmbiguousOrder](AmbiguousOrder.cod) with two matching comparisons.

## Selection and retention

[CompareOrder](CompareOrder.cod) prints 1 then 41 when the first operand
departs, and 1 then 2 then 41 when the second departs. Only the complete
call prints 1, 2, 11 and 42. The 11 comes from the selected procedure
comparison, before the successful result is negated.

[Preferred](Preferred.cod) returns 41. An explicit equality keeps a
failing comparison out of direct calls, generic calls and the set.
[DerivedFault](DerivedFault.cod) selects only the failing order. The
first insertion and a miss on a different full hash must skip it. A
direct inequality test, a constrained call and a negated membership
test each enter it and preserve the pending true result. Expect 41.

[FirstNatural](FirstNatural.cod) and [NaturalLast](NaturalLast.cod)
repeat FirstExact and FirstFolded with [Natural](Natural.cod) supplying
the exact comparison. Expect four 41s in either order. The third
insertion grows the index before the two spellings are probed.
Removing `a1` then removes `A1` only in the folded table, which selects
its equality through [Stock](Stock.cod). All three interpretations
retain B2 and C3.

[ForwardTable](ForwardTable.cod) selects a comparator that would fail on
the short keys. Its `contains` calls still use each table's original
comparison. Both tables find `A1`. Only the folded table finds `a1`.
The same folded hash on both spellings forces the equality test.

[Retaining a key](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/libraries/Collections.md#retaining-a-key)
requires copying the first spelling into the table owner. FirstSpelling
visits `A1` with value 3 and `B2` with value 2, encoded as 653662. After
removal and reinsertion it visits `B2` with value 2 and `a1` with value 4,
encoded as 662974. Reject [ImplicitVisit](ImplicitVisit.cod) at
`utf8_byte`. Its readonly key still has type Bin.

The collision in Tombstones depends on this implementation's hash.
Both keys contain a zero byte, and they differ only after that byte.
GrowthLimit similarly probes the current layout with `noreuse`.
At limits 304 and 384 bytes for 32- and 64-bit regional pointers,
the rejected growth preserves the first two values in order (1122).
At 312 and 392 bytes, all three values are visible (112233).

## Generic key checks

CheckQuery calls the key's own hash method under the helper's ordinary
`K <: Hashable` bound. It never reads a bucket. Reject
[OtherQuery](OtherQuery.cod) even though `admit_query` always returns true.
The table fixes K to Bin and the query comes from Replica.

In EntryKeys, `first:String` and `spelling_copy:String` keep the same
target as their operand. Only `make String(first:String)` creates a copy.
The entry still selects that copy after growth, including the zero byte
and the final `X`.

## Dotted dictionary count

[CountMember](CountMember.cod) exercises the first imported generic product
method under [Calls § Named dotted calls](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/Calls.md#named-dotted-calls)
and [Collections § Collection operations](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/libraries/Collections.md#collection-operations).
The [dictionary](../../../booter/library/containers/dict/__modu__.cod) supplies the method.

Check declarations and run at both compiler widths. Expect two lines
containing `2`. The method sees zero entries before insertion and one after
the first put. Updating A1 through a1 leaves two entries. The final call
uses a grouped alias of the same dictionary. The independent [free
function](CountDecoy.cod) must still give 97 at the bare call. With only
the type view, the dotted call needs no selection of a free `len`.

For a selection failure, replace just the method body with
`return index_length(self.index) + 1:UInt64`. This expression exceeds
the current generic body profile. Both commands must reject the selected
method at a call instead of returning 97. Binding the count to a local
before adding is supported.

[The empty count command](empty/__main__.cod) uses the same declaration
through the aggregate's renamed dictionary. Translate it with the seed,
link with the runtime and run it. Also run it with the checked booter.
At both compiler widths expect two zeros, one for each owner width. The
bare call must still return 97. The seed can execute this readonly query.
Its separate limit on the String bound at insertion leaves CountMember's
populated cases with the booter.

Without the member, the selected free function should give 97 for a dotted
call too. The current missing-field diagnostic for that case is a compiler
limitation.

## Dotted and infix membership

[Collections § Collection operations](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/libraries/Collections.md#collection-operations)
counts a key with a zero value as present.

Check and run [CheckMembership](CheckMembership.cod) at both compiler
widths. Expect 41 twice. The scanner borrows a1 from another store.
The selected dictionary finds A1 at zero while the [bare
function](ContainsDecoy.cod) always declines. The last probe after
removal must miss.

Run the same driver with the move observer above. Expect one movement
marker before each 41. The grouped receiver selects the dictionary
before read_key grows the store. The query still needs the original
dictionary with the live backing.

Under [Source § Symbolic tokens and operations](https://github.com/e-wrks/cod-lang/blob/b2129ee/spec/Source.md#symbolic-tokens-and-operations)
both `in` and `not in` call the collection's membership method once.
CheckMembership requires both infix answers to change after removal,
even with the free decoy selected.

[MembershipOrder](MembershipOrder.cod) first reads the key a1. Building
the [shelf](Shelf.cod) replaces the scanner field with xx and grows the
same store. The shelf accepts only a1. Expect 12 twice, with a movement
marker before each 12 under the observer. Replacing the condition with
the negation of the corresponding `in` test must give the same trace.

[FailedUpdate](FailedUpdate.cod) tests `not in` in a pending assignment.
The comparison throws before complementation or assignment. The pending
Boolean must stay true and the driver must still print 41 twice.

## Membership and slot loans inside a generic helper

[ForwardTable](ForwardTable.cod) calls `table.contains(key)` in two
ways. The `present` helper names the dictionary family through an
alias. The `listed` helper uses only a map bound. The comparator selected
in this module would fail on the short labels.

Check and run FirstFolded and FirstExact at both widths. Each prints
41 four times. Both tables find A1. Both give a1 the same hash as A1,
but only the folded table finds a1. The probe comes from a second
region with the opposite pointer width. Each helper uses the key
operations that the table selected at construction. The bounded
`borrow` helper lends the A1 slot for a write of 37. The readonly
`read` helper finds 37 for a1 only in the folded table.

FailedUpdate checks infix negation, bounded membership and a pending
slot binding when the table's comparator fails. The pointer stays null,
the Boolean stays true and the previous entry survives. Expect 41 twice.

The trusted seed reads these membership declarations on the compiler's
path through containers.zip. It can execute a direct query on a generic
product with a simple body. The dictionary and set bodies reach a seed
limit checking String against Hashable. A reached infix query also has
a seed translation limit, including when a free contains is available.
Use the booter for the populated and key-first observations.
