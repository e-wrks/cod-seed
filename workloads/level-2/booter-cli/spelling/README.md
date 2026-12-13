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
Translate it with the seed and link with entry.c as for Spelling.cod.
The observer expects 41. The flag walk counts five elements, the
empty spelling has no current item and two cursors over one borrowed
array read 界 and a independently. The source selects no library names.
The bundled implementation lives in
[RuneArray.cod](../../../../booter/library/containers/interfaces/RuneArray.cod).

To check local member selection independently of provider discovery,
concatenate RuneArray.cod and Iterate.cod in that order. Use the same
entry.c observer with the booter at both widths. For the movement
check, append Loan.cod starting at `array Growth` to RuneArray.cod
and change each `start(x)` to `x.iter()`. This includes the cursor
over `flag.items`. Use the same movement observer and expect 41 with
two moves. An explicit UInt32 axis works too. Replacing the formal
receiver with a named array, a UInt64 axis or a UInt32-backed brand
must leave the call without an applicable member.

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
