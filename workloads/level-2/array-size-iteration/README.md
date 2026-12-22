# Array counts and traversal

Use [CoD v0.7.3](https://github.com/e-wrks/cod-lang/releases/tag/v0.7.3)
[Collections](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/libraries/Collections.md#array-size-and-index-type)
and [Iteration](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Iteration.md#direct-iteration-over-an-iterable).
Run from the root of a matching build.

```sh
./build.sh
./build.sh selfcheck
testdir=workloads/level-2/array-size-iteration
python3 "$testdir/check.py" build/bin/cod-seed
python3 "$testdir/check.py" build/bin/cod-booter
python3 "$testdir/check.py" build/checked/bin/cod-booter
```

The trusted translator runs the supported valid sources through bitcode
and an independent link. It uses the ordinary single-brace indexed loop
in Names. Each booter separately checks declarations, emits providers,
emits and links bitcode and hosts the client. Rejected sources must
produce a location and leave both output destinations empty.

Counts checks the UInt8 stop at 255 and bounds failure at that stop.
Layout checks the UInt32 maximum without allocating a large array.
Image changes a valid 255 count to 256 in a file with spare capacity
and repairs its checksum. Opening it must yield the failure marker 92.
The no-bounds-checks control retains the capacity error.

NativeRow exercises the image compiler's own access pattern. A helper
replaces an initially empty array of C records through a writable slot.
A lent lexical word places the array in the booter's growing span.
After growth, read an independent byte, a byte field in row zero and
a word in row one. The seed checks the same values on fixed storage.

Moving, Loans and Nullable require a real move observed in the linked
client. Rebinding the source preserves the initial selection. Replacing
the current and next slots preserves the old target at this visit and
changes the next visit. Two nulls take two trips through the body.
Runes compares direct and explicit iteration. Zip uses ordinary library
calls. The packing-slip example checks the named cursor and its effects.

## Paper inputs

Supply an optional directory as the second argument to the booter
runner to check the original registrations, direct loops, duplicate
names, empty input and rollback. The runner verifies the input hashes.
Use these versions of `papers/examples/CommitNotice.cod` in cod-effects.

* [Control.cod](https://github.com/e-wrks/cod-effects/blob/61565fe63ad3257947abc0a9c816c441b680ffa6/papers/examples/CommitNotice.cod)
* [Merged.cod](https://github.com/e-wrks/cod-effects/blob/07a036af0689fd96ecc1b165c8f9bf12b526bb9b/papers/examples/CommitNotice.cod)
* Rebind.cod is the separately supplied CommitNotice-rebinding-repro.cod.

Removing just the two text assertions from Merged reproduces the
[9ee3e53 caller](https://github.com/e-wrks/cod-effects/blob/9ee3e53484c3a7d7edc9f9f6d97fc5c046ee55ce/papers/examples/CommitNotice.cod).

## Authored cursors

[Custom](Custom.cod) uses a separate product conformance and a fresh
view borrowing the receiver. Direct and explicit loops must produce
`10 20 30 0 40 20 30 1 40 20`. The runner checks the source call
prefix 7, mutation, rebinding, observed growth, early completion, a
local supply and a failure in each method. The handler marker 91 must
terminate the trace at the failing call. The booters also reject
missing coverage, including an advance in an empty loop.

[TagManual](TagManual.cod) reads two 17s through an array field.
With the packing-slip cursor's observable advance, Explicit, Authored
and Local must all give `17 40 17 40`. Text and TextRelay compare
direct and explicit Rune visits on `"a界"`. ZipString pairs the
Runes from two String inputs. Explicit iteration over
arrays of String and zip of those loans are still separate limits.
See [the implementation note](../../../design/ArrayIteration.md#authored-iteration).
