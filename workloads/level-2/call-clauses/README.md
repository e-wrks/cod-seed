# Call clauses and lexical placement

These checks exercise [v0.5.2 declaration and call clauses](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#declaration-and-call-clauses). Run from the repository root after `./build.sh selfcheck`.

```sh
bash workloads/level-2/call-clauses/check.sh build/bin/cod-booter
bash workloads/level-2/call-clauses/check.sh build/checked/bin/cod-booter
```

## Which declaration runs?

[Declaration and call clauses](https://github.com/e-wrks/cod-lang/blob/9e12d921ef3ab76260c5e14c7c3490eee0233af3/spec/Calls.md#declaration-and-call-clauses) put the public binders in declaration order. In [Prices](Prices.cod) a bare 7 fits both index types. The labels A and B each identify one applicable declaration. With a typed UInt8 the B call still uses the UInt32 declaration, including when declaration order changes. A positional `here` leaves both candidates for ordinary ranking. [Digest](Digest.cod) selects an alias and uses the original K. The visit variant selects the table's actual owner before its trailing supplier.

[Quote](Quote.cod) can determine T only from the invocation clause. Handling and HolidayParcel both start in the same method, with different continuations. The two orders give 130/230/260/100/130 and 230/130/100/260/230. [Card](Card.cod) also infers T from an ordinary argument. Its local sample costs 100 cents. The offer costs 230 after the factory returns, including through an explicit tail transfer. The edits test disagreement, duplicate and unknown slots, missing inference, nominal bounds, and position after an out-of-order label.

## What survives?

[Forwarded lexical placement](https://github.com/e-wrks/cod-lang/blob/9e12d921ef3ab76260c5e14c7c3490eee0233af3/spec/Calls.md#forwarded-lexical-placement) binds `there` for each declaring invocation. [Pair](Pair.cod) receives two targets in the forwarded owner. An override on the outer call alone makes those targets incompatible. [Input](Input.cod) checks the role even with an independent result.

[Placement](Placement.cod) prints each construction, then the cleanup marker 7 and the surviving offer. The synchronous supplier returns outward. A fresh full scope finishes locally. A tail transfer runs cleanup before entering the prepared call. A replacement during cleanup skips that call. A regional owner, an escaping local override and allocation without authority must fail checking.

## Static rules

[Choice](Choice.cod) consumes the exact type `Choice[Choice[Note, Frame], Route]` as a [type literal](https://github.com/e-wrks/cod-lang/blob/9e12d921ef3ab76260c5e14c7c3490eee0233af3/spec/Source.md#type-literals). Both ordinary calls print 1. Writing the inner type directly leaves one call. The failing `Note::value` stays unused. Reversing the inner pair after a good call fails checking. A division failure in the first call prevents the outer call.

This is the local binary family case with two unconstrained type inputs. Applied rule constraints, imported composition, a parser operator and grammar execution remain separate work. The ordinary fixed family check with an explicit clause supports up to four surviving candidates. The seed reads the new clauses and reports a translation limit for reached explicit calls. [Indexed](Indexed.cod) checks reader boundaries only. The seed parses the suffixes and the booter reaches the first unresolved type in the outer call. This does not demonstrate execution of a generic call operator or invocation of an indexed callable. The former braced and ungrouped clauses are tested only in temporary negative sources.
