# Borrowing a tree from either owner

[Results and cleanup, bounded existential owners](https://github.com/e-wrks/cod-lang/blob/e1ba204acdbee379a70ac4a0ebe01b3fc57cf065/spec/ResultsAndCleanup.md#bounded-existential-owners)
assigns the choice of N to the producer. [Select.cod](Select.cod),
[Compare.inc](Compare.inc) and [Prefer.inc](Prefer.inc) preserve the ordinary
examples in [Parameter unification](https://github.com/e-wrks/cod-lang/blob/e1ba204acdbee379a70ac4a0ebe01b3fc57cf065/design/ParameterUnification.md#when-the-result-chooses-its-owner).
A call can name X and Y in a call clause. It cannot supply N.

Run from the repository root after the [regular bootstrap](../../../README.md).

```sh
ulimit -s 65536
python3 -B workloads/level-2/borrowed-result-owners/check.py build/bin/cod-booter
python3 -B workloads/level-2/borrowed-result-owners/check.py build/checked/bin/cod-booter
```

* [Run.inc](Run.inc) starts with three equal atoms. Two trees share an owner.
  The first targets in different regions can have equal offsets. Both runs
  print 43, 47, 53, 43, 43, 53 after edits. A separately linked executable
  forces both regions to move, at both regional pointer widths.
* [MoveCleanup.inc](MoveCleanup.inc) forwards the original selection. During
  cleanup a writable marker moves the same region and increments the selected
  atom. The independently opened loan must still identify the original tree
  and read 42 or 54. The linked control observes four more moves.
* [Choices.inc](Choices.inc) distinguishes owner identity, target identity,
  selection of the cached target, guarded equality of atoms and the
  long-lived result. Four actual trees and two flags give 64 cases.
* [Custody.inc](Custody.inc) proves the selection before consumption.
  Testing after consumption is too late. [Cleanup.inc](Cleanup.inc) replaces
  a pending selection and separately cancels delivery. Expect 47 and 73.
* The checker runs declaration, C provider and hosted commands. Rejections
  must leave fresh provider directories empty. The tests distinguish a
  missing proof from an inequality proved by the enclosing branch.

This exercises local ordinary procedures with a single borrowed readonly
record result, one explicit binder and up to two distinct owner roles.
The checked implementation transports the locator and the actual controller
through the ordinary result area. Opening the owner confers no allocator.
The C++ seed translates the booter. The two CoD compilers check these sources.

## Saving a reader

Run the second suite with each regular booter.

```sh
python3 -B workloads/level-2/borrowed-result-owners/readers.py build/bin/cod-booter
python3 -B workloads/level-2/borrowed-result-owners/readers.py build/checked/bin/cod-booter
```

[Reader.cod](Reader.cod) uses the [returned reader](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/ResultsAndCleanup.md#opening-an-owner-on-a-returned-reader)
from the design. The caller of `pick` inside `compare` has no proof that A
and B agree. Two loans from the saved selection share the owner opened by
`pick`. Moving the binder inside the invocation result makes the second
loan independent. Test the two owner names or supply the same input twice
to establish sharing. The implementation of `pick` stays identical.

The executable uses two projected trees in the same region as their
readers. Its copy of the saved selection still reads 47 or 53 after a
forced move. The projection entry returns a locator in that backing.
The test covers independent roles during checking and two live targets
at run time. It does not demonstrate a remote tree owner, a changing
target on repeated calls or an arbitrary stored reader ABI.

The [owner equality](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/Calls.md#specificity-of-input-owner-equalities)
controls reverse the shared overload's return order. In `demo`, sharing
is provable. In `compare`, only the independent overload applies.
For borrowed records the suite also permutes crossed, identical, strictly
stronger and incomparable patterns. Both positional and labelled calls check
the requirements after mapping the arguments. If two patterns compete,
the diagnostic identifies the conflicting input pairs.

## Choosing a method after owner tests

[Chain.cod](Chain.cod) calls `score(a,b)` when `X is Z && Z is Y`.
That path proves the inputs share an owner. The shared-owner method
applies and wins in either declaration order, giving **1 3 1**. Adding
`&& X is Y` leaves the result unchanged. With only `X is Y || X is Z`,
one branch lacks the proof, so the two-owner method gives **2 2 2**.
See v0.7.1 [owner tests](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#receiving-and-testing-an-owner)
and [input owner specificity](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#specificity-of-input-owner-equalities).

```sh
python3 -B workloads/level-2/borrowed-result-owners/chain.py build/bin/cod-booter
python3 -B workloads/level-2/borrowed-result-owners/chain.py build/checked/bin/cod-booter
```

The variants check which facts hold inside a guard, after early exits
and at joins. In the following guard, the second test establishes that Z
and Y are the same owner. Either successful arm of the first test then
establishes X is Y.

```cod
if ((X is Z || X is Y) && (Z is Y || false)) return score(a,b);
```

Both orders of these tests give **1 3 1**. Replacing `false` with
`Y is Z` preserves the proof. A call between the tests can use only the
two-owner method. Replacing `false` with `X is Z` leaves the complete
guard insufficient too. The shared method alone rejects these last two
calls in all five commands.

Reading `b.atom` in the shared method gives **41 3 43**.
Testing `a is b` gives **1 3 0**. The third call has two distinct trees
in the same region. Both inputs remain readonly. The trusted seed builds
the first booter but stops at the owner test in this caller (7:9).

## Collecting reader guarantees

[readers.py](readers.py) changes the two input readers of `pick` to
contribute their complete published guarantees to
[an owner set](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/Calls.md#collecting-producer-bounds).
A helper can call the returned reader and forward its loan. Reusing a
singleton permits the same-owner consumer. Passing the same reader twice
when it can return from A or B still requires a test on two results.

The three-reader case builds two successive selections. In the body,
A, B and C are independent. The result can promise `within (A,B,C)`.
Changing only that bound to `within (A,B)` fails for C, including when
the inputs have bounds A,B and B,C. Selecting the third target instead
shows 59 before growth and 61 afterwards. A separate declaration
collects S and U independently and either promises `within (S | U)` or
forwards just the second reader under U.

These checks use local fixed signatures and binary calls. The reader
application keeps checked links to prior results. The explicit result
list can describe more owners than this profile can instantiate in a
single call. An application requiring more than two independent new
terms at once stops during checking. The executable tests use the
existing one-backing projection. These local selectors do not exercise a
multi-owner Parsed view or the library Alternative operation. The trusted seed
translates the compiler. Both regular CoD booters check and run the
reader clients.

## Readonly choice in the bundled parser

[CoD v0.7.0, Monad § Invocation contracts under composition](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/libraries/Monad.md#invocation-contracts-under-composition)
combines the published result owners of two readonly readers. Run the
following from the repository root after `./build.sh selfcheck`.

```sh
for driver in build/bin/cod-booter build/checked/bin/cod-booter; do
    python3 -B workloads/level-2/borrowed-result-owners/choice.py "$driver"
done
```

* [Cold.cod](Cold.cod) is the [unchanged caller](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7898771891).
  Constructing the choice prints 19 without opening a session.
  [Projected.cod](Projected.cod) calls both orders inside `during`. The
  results read 41 and 43, then 47 and 53 after growth and mutation.
  Its typed `pure[val UInt64](41:UInt64)` and local receiver controls
  give 41 and 43. The same choice with a bare first operand returns
  41, zero or the UInt64 maximum when selected first, and 43 when
  the other reader runs first. Under the existing
  `cap-operations/observe.py` reservation observer, adding the choice
  takes four requests to five. Total bytes go from 40 to 72 at 32 bits
  and 48 to 80 at 64 bits.
* In [Choice.cod](Choice.cod), the first method reads `a`. When it also
  needs `x`, ordinary rejection lets the second method read the same
  `a`. The successful method changes its selected tree to 49 and redirects
  its field. The delivered loan still names the selected tree after a
  forced move. Exhaustion and cut both report byte 1. The caller sees
  cursor 0 and 1 respectively. Failed cleanup keeps the edit and the
  pending 88, skips the sibling and enters the handler. A separate
  checked throw exercises the same cancellation independently.
* [choice.py](choice.py) also checks distinct formal owners A, B and C,
  a repeated wide reader, missing supplies and negative cases with
  withheld providers. A and B require an equality test for two
  independent results. Two contributions of A alone permit direct use
  and forwarding to a formal with one fixed owner.
  Each result comes from the same physical backing as its receiver in
  these runs. Independent backings and Parsed views remain outside this
  test. The trusted seed translates the compiler. The two CoD booters
  check and run these callers.

## Keeping the source and selected tree

[CoD v0.7.0, Collecting bounds from readers](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/ResultsAndCleanup.md#collecting-bounds-from-readers)
fixes B from the input bytes and opens R on each successful delivery.
[Reduced.cod](Reduced.cod) preserves the [declaration reproducer](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7900086223).
[Parsed.cod](Parsed.cod) uses the [same parse body](https://github.com/e-wrks/cod-lang/blob/v0.7.0/design/ParameterUnification.md#carrying-an-owner-set-through-a-reader)
with the bundled parser and choice. After the regular bootstrap and selfcheck,
run the following in the repository root.

```sh
ulimit -s 65536
for driver in build/bin/cod-booter build/checked/bin/cod-booter; do
    python3 -B workloads/level-2/borrowed-result-owners/parsed.py "$driver"
done
```

The first arm reads `a`. When it then requires `x`, the second gets to
read the original `a`. Reader cleanup changes the selected past offset
to 11 and redirects the receiver field. The published body keeps the
selected target and saves 11. Wrapper cleanup edits both trees again.
The single-brace callback returns the fresh result through `during`.
The caller first inspects it after the run owner has closed.

| Selected arm | Source byte | Saved first and past | Live past | After growth and edits, byte / live past / saved past |
| --- | --- | --- | --- | --- |
| First | 97 | 1 / 11 | 17 | 98 / 45 / 11 |
| Retry | 97 | 2 / 11 | 21 | 98 / 49 / 11 |

The executable asserts target identity after growth. Two separate links
force both owners to move at both regional widths. Exhaustion and cut
each reach 99. A cleanup error reaches 73 and leaves the sentinel 88.
The suite also cancels at the parser and after preparation of the outer
result, checks the direct reader, reorders the labelled components and
rejects escaping or writable loans. Rejected inputs leave no provider.

The checked implementation handles local nominal views with one opened
readonly record reference and one fixed source role. A fresh call can
forward the six result words, including the two locator and controller
pairs, under the [lexical record delivery rules](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/ResultsAndCleanup.md#lexical-record-results).
Two independent openings for the same result role and the ordinary alias
of a record formal remain outside this profile. Independent X, Y and Z
bounds are checked statically, including loss of each alternative. Both
executions keep the tree and receiver in one backing, separate from the
source. The trusted seed translates the booter. The two CoD booters check
and run the reader.

## Literals in a fixed constructor

[LiteralPure.cod](LiteralPure.cod) and [LiteralItem.cod](LiteralItem.cod)
preserve the [two original reductions](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7900077956).
The applied member fixes the parameter type under CoD v0.7.0
[Storage § Member type inference in make by ctor](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/Storage.md#member-type-inference-in-make-by-ctor)
and [Source § Numeric inference and text literals](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/Source.md#numeric-inference-and-text-literals).

```sh
ulimit -s 65536
for stage in bin checked/bin; do
    python3 -B workloads/level-2/borrowed-result-owners/literals.py build/$stage/cod-booter
    python3 -B workloads/level-2/borrowed-result-owners/choice.py build/$stage/cod-booter
done
```

* [literals.py](literals.py) checks declarations, provider output and
  hosted execution. A negative case must leave the provider directory
  empty. The local and nongeneric constructors print the stored value.
  The import alone checks construction. The choice above invokes it.
* In [LiteralSelect.cod](LiteralSelect.cod), `7:UInt8` selects 41,
  `7:UInt64` and bare 256 select 53. Bare 7 fits both and is ambiguous
  in either declaration order. Only the separate `val tag <- 7` uses the
  UInt8 default. A brand requires an explicit annotation.
* [RegionOptions.cod](RegionOptions.cod) checks
  [Storage § Region construction options](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/Storage.md#region-construction-options).
  The markers are 1, 2, 3, 4, 41 for widths 32 and 64. Width 17 gives
  1, 2, 9. Substituting bare 17 for the second call gives 1, 9 and
  skips the last option and root initialization. The trusted seed
  translates and links the marked, bare and invalid-width runs separately.
  The booters cover the generic constructors, reader and diagnostics.

### Fixed unary arguments

The same two scripts cover the [v0.7.1 follow-up](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7902116557).
An explicit member fixes the constructor parameter before the call.
[Argument binding](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#argument-binding-and-defaults)
uses the public parameter name. The field has its own name.

```cod
const ref saved = make Item[UInt64](41 -> x) in g
val byte <- 255:UInt8
action cached:[-> UInt64] with Parsing in g = make pure[val UInt64](41 -> item) in g
action fresh:[-> UInt64] with Parsing in g = make pure[val UInt64](byte -> item) in g
```

* The local field `saved.n` gives 41. Calling `cached <|> fresh` and
  `fresh <|> cached` gives 41 then 255 at each width. A marked argument
  prints 7 once before the construction marker 19 and the two calls.
  Both typed literals and locals use [lossless conversion](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#numeric-conversions).
  Narrowing, brand changes and the field labels `n` and `value` fail.
* Replacing 41 by -1 in LiteralItem reports 7:23 and still reaches an
  appended bad return at 11:33. The dependent read stays unchecked,
  with status 8. A diagnostic budget of one stops after the first error.
* This covers a supplied unary argument in a fixed regional product
  with one field initialized from that argument. Omitted defaults and
  multi-argument labels remain outside this path. The trusted seed
  translates the booter. Direct generic caller testing uses the two
  checked drivers.

## One saved choice with two tree stores

[Delivery.cod](Delivery.cod) builds `cached <|> fresh` once with the
bundled `Alternative[Parsing]`. The two receivers and the choice live in
`g`. The two trees live in independent `Store` regions. Each call to
`relay` borrows a tree in each store, opens a fresh parser session and
forwards the saved choice to `parse`. Its `read() where [X,Y]` supplies
the stores to the selected entry. Either arm can be reached with those
same arguments. Only a successful return selects a result owner.

This exercises CoD v0.7.1 [root access and owner roles](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#root-access-and-owner-roles),
[owners bound at action invocation](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#owners-bound-at-action-invocation),
[invocation contracts under composition](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/libraries/Monad.md#invocation-contracts-under-composition)
and [collecting bounds from readers](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#collecting-bounds-from-readers).

Run after the regular bootstrap and selfcheck.

```sh
ulimit -s 65536
for driver in build/bin/cod-booter build/checked/bin/cod-booter; do
    python3 -B workloads/level-2/borrowed-result-owners/delivery.py "$driver"
done
```

On each success the reader writes 11 and redirects its store's root in
cleanup. The parser saves the selected tree's offsets before the relay
changes both live trees. The caller inspects both receipts after the two
sessions have closed.

| Call | Selected target | Saved offsets | Live past on return | Live offsets after edits |
| --- | --- | --- | --- | --- |
| First | Original left | 1, 11 | 17 | 61, 45 |
| Second, after a consumed miss | Original right | 2, 11 | 21 | 67, 49 |

Both source loans see byte 98. The script forces all four backings to
move at both widths, first with both results live and separately between
invocations. Reversing the named arguments reverses the targets.
Switching the stores on just the second call returns the left spare
(first offset 3). Explicitly using X twice permits a singleton bound.
With independent X and Y the relay must retain both possibilities.
Two openings cannot supply a single owner to `sameOwner` without proof.

Exhaustion and a cut each reach 99. Failed cleanup reaches 73, preserves
the first saved past of 11 and leaves 88 in the second destination.
For checked exceptions an explicit catch in `parse` prints 71 or 73
before requesting rejection. The first departure bypasses a viable
sibling. Removing the catch blocks delivery. Each negative runs in
declaration, provider and hosted modes with no emitted provider.

The implemented case uses two invocation roles with local schema
declarations, an explicit call clause, a readonly record loan and a
local relay with writable input markers. It requires matching schema
identities. General structural adaptation across declarations, imported
regional reader contracts and arbitrary action fields remain outside
this check. A fixed root slot still allows writes to a writable target.
Neither a cross-region receiver field nor two separate receiver owners
are needed or admitted. The trusted seed translates the compiler.
The two CoD booters check and execute this workload.
