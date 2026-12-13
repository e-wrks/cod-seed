# Flag spelling as Unicode scalars

[CoD Source, Static Rune arrays](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Source.md#static-rune-arrays)
defines the spelling used by the flag matcher. Spelling checks every
position of `Rune["--run"]` and reads the same five scalars through a
readonly array parameter for both the expanded text and an explicit
list. These reads cover four-byte scalar storage, a zero in the middle
of the array and a combining mark. An empty spelling has size zero.

At both pointer widths translate Spelling.cod with a C provider and
link the object and generated provider with entry.c and the runtime.
The observer prints 41 on success. Runtime.cod must reject at `s`
because a String binding supplies no static Rune element.

The same checks apply to the seed and the booter, including the
single-element spelling with a trailing comma. Run Empty.cod with the
booter. Its first indexed read must take the bounds handler and print
41. To probe the axis boundary use a readonly `array[Rune, UInt8]`
parameter. A literal containing 256 copies of 界 fits at indices 0
through 255. One more must fail during checking.

Loan.cod isolates delivery of the lexical cursor through the free
function `start`. Use each compiler with the existing
[Linux movement observer](../seed-view/observe.c) and link with
`-Wl,--wrap=mremap`. Expect `41 with 2 observed moves`. The source
binding selects a second array after the first cursor is created.
The index expression then moves the backing. Both cursors still
read the original three-element array. Separate static cursors check
their independent positions on different scalars.

Iterate.cod uses the builtin member from
[Collections, Iterables and zipped traversal](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/libraries/Collections.md#iterables-and-zipped-traversal).
Use each compiler and link with entry.c as for Spelling.cod.
The observer expects 41. The flag walk counts five elements, the
empty spelling has no current item and two cursors over one borrowed
array read 界 and a independently. The source selects no library names.
The bundled implementation lives in
[RuneArray.cod](../../../../booter/library/containers/interfaces/RuneArray.cod).

Check Borrowed.cod alone and run CheckBorrowed.cod at both widths.
The helper has no import or literal. It selects the method on the
formal and the separate caller prints 41. An explicit UInt32 axis
works too. A named array, UInt64 axis and UInt32-backed brand do
not acquire the builtin member.

For a movement check through the public cursor, use the region and
growth procedure from Loan.cod. Take two cursors with `selected.iter()`
before rebinding selected. Advance only the first, call grow and check
that the first reaches the third 界 and then exhaustion. The other must
still read the original first 界. Expect 41 and two observed moves.
The cursor methods do all component access in the defining module.

To isolate the cross-module call with the installed provider already
reached, prepend this selection to Iterate.cod in a project without a
local containers package.

```cod
using "containers/interfaces/RuneArray.cod" RuneArrayIter as Guard;
```

The same observation must hold with the provider reached privately
through a dependency. The installed leaf owns the implementation.
The name Guard only selects the cursor type. Moving the same source to
a sibling file must never make that copy the builtin provider.

Check the selection order by moving the import of Guard into a
third module with an unrelated exported function. Select that function
before and after Borrowed in CheckBorrowed. Both orders must print
41. If Borrowed declares its own method with the same array receiver
and name, the call must be ambiguous in both orders and without the
third module. A free function named iter cannot replace the member.

## Traversal through a bound

`CheckTraversal.cod` selects only two helpers. `Traversal.cod` selects the
standard `Iterable` under a local name. With the bundled interfaces module,
the seed translates this C entry at both widths. Link with the same
`entry.c` as above. The expected 41 requires counts 5, 0 and 3, then
checks the second scalar in both UTF-8 and ASCII input. Both empty
and singleton inputs must return false without reading past the end.

For the booter use `--check-declarations` and `--run` on
`RunTraversal.cod`. Expect 5, 0, 3 and 41. The checked C-provider
declaration also works. Emitting the C-entry object hits the separate
dependency startup restriction in this booter.

The interfaces module declares the relation alongside its cursor selection.

```cod
using "./RuneArray.cod" RuneArrayIter;
export type Iterable[T];
data array[Rune] <: Iterable[Rune];
```

The private selection brings in the installed cursor. The declaration
establishes the nominal relation. A different unary head with only the
same cursor selection fails the bound. See [Collections § Iterables and
zipped traversal](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/libraries/Collections.md#iterables-and-zipped-traversal).

## Two traversal bounds

Use the same C entry for `CheckPrefix.cod`. The independent two-input
generator in `Zip.cod` selects only the protocol. Its client selects
`String` from `string` for both the relation and the cursor. Link at
both widths and expect 41. Reversing the two type clauses preserves
that answer. Substituting `./StringRelation.cod` for `string` supplies
only the relation. It permits an unused bound but leaves the generator
without the cursor it needs.

The final required character distinguishes `--ptr-bits=32` from
`--ptr-bits:32`. Both inputs produce enough pairs. A mismatch must
leave the loop immediately. The counter counts equal Runes, so
`a界` uses two pairs and the remaining rocket is outside the prefix.

## Overloaded generators

`CheckEndpoints.cod` selects one family under a new name. Both
producers in `Endpoints.cod` yield the same labels. The two-input
call receives a and b. The three-input call receives a and c.
Both receivers put the last item first. Link with `entry.c` and
expect 41. For a negative, remove the second argument of the
two-input call and keep the same receiving list. No method accepts
that input count.

The bundled containers entry exports one `zip` family for two through
five inputs. Here each input offers a Rune. The [packing slip](../../packing-slip/README.md)
mixes Rune and UInt64 offers. Test the same prefix through `using "containers" zip;`
and the three-way case with a middle empty array. Even if testing
the third cursor would fail, the middle cursor ends the group.

## Selecting yielded values

Run `RunReceiving.cod` against the bundled containers aggregate. Expect
41. The first loop receives two of three offers in reverse order. The
second binds the first offer twice and the second once. The producer
still prepares the entire group once, including any omitted value.
The receiving names must be distinct. See [CoD Iteration, Generator and
loop body](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Iteration.md#generator-and-loop-body).

## Signed comparison result

Translate `CheckOrder.cod` with the seed at both widths and link
with the same C observer. Expect 41. The imported comparison updates
an Ordering local initially set to EQ. In the emitted LLVM, its
one-byte load sign-extends to the call word. The separate UInt8 load
zero-extends. The low-end alias leaves the next canonical value at 0.
Making the last canonical code 127 and adding an implicit successor
must fail. See [Source, Typed enum domains](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Source.md#typed-enum-domains).

## Selected comparison

Translate `CheckRuneOrder.cod` at both widths and link with `entry.c`.
The client selects only the fulfilled operation under a rename and
gets the enum from its defining vocabulary. Expect 41 after LT from
two literals, EQ on the first pair of scalars and GT after both
cursors advance. Changing the first selection to the vocabulary
alone leaves the operation without an implementation. Selecting
only the head from RuneOrder introduces no bare operation.

See [Ordering, Natural and cross-type order](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/libraries/Ordering.md#natural-and-cross-type-order)
and [Calls, Knowhow constraints and free operations](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Calls.md#knowhow-constraints-and-free-operations).
