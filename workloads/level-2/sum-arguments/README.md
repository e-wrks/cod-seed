# Nested sum payloads and fresh reader arguments

[Scoped.cod](Scoped.cod) fills two rows of a capture table. The slot at
row 0 must survive both writes. Interpret a controller by adding 40 to
its site and an owner word by reading the site unchanged. The expected
trace from [the caller](__main__.cod) is **17 41 59**, including when
each payload is named before the write.

[Nested.cod](Nested.cod) removes the array and uses a writable formal.
[Token.cod](Token.cod) passes a freshly constructed delimiter to
`mark_delimiter` from [TokenBuffer.cod](../../../booter/cod/syntax/TokenBuffer.cod).
Closing, first and past must give **41 11 19**.

[Reader.cod](Reader.cod) lends a fresh alternative to a readonly
formal. The [replay](check.py) keeps the declaration and its meaning
when selecting the same reader directly or by re-export. A populated
slot gives **41** and both fieldless spellings give **91**. The
three-owner version also mixes named and fresh inputs. A scalar
overload on the result selects the UInt64 method. The tests check
shadowing, a different sum with the same field, incorrect field names
and types, and writes to readonly targets. The fresh writable argument
and the overloaded sum reader record current compiler limits.

From the repository root after `./build.sh` and `./build.sh selfcheck`, run

```sh
python3 -B workloads/level-2/sum-arguments/check.py build/bin/cod-seed
python3 -B workloads/level-2/sum-arguments/check.py build/bin/cod-booter
python3 -B workloads/level-2/sum-arguments/check.py build/checked/bin/cod-booter
```

The trusted seed translates the positive inputs. Each booter checks
declarations, generates the C provider, emits bitcode and an object,
and runs hosted. The script also links each emitted artifact separately
with Clang at `-O1`. Refusals must be located and leave no output.

See CoD v0.8.2 [nominal declarations and construction](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Storage.md#nominal-declarations-and-construction),
[argument binding](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#argument-binding-and-defaults)
and [declaration identities](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Modules.md#declaration-identities).

## Writing through a local reference

[transfers.py](transfers.py) starts with the slot and reader in
[Reader.cod](Reader.cod). In this example the input rebinds `a`
after the transfer has already selected its target.

```cod
ref a = make Slot { site <- 17:UInt64 }
behave @print(read(a <- make Slot {
    site <- { a = make Slot { site <- 19:UInt64 }; 41:UInt64 }
}))
behave @print(read(a))
```

Expect **41 19**. Rebinding before the transfer instead lets
`site <- read(a) + 22:UInt64` read 19 and write 41 into that slot.
A throwing field initializer prints 71 once, its catch prints 73,
and the unchanged target reads 17. Changing the named source to
`Blank` after a copy leaves the destination at 41.

The small and large controls retain a neighboring word while the
input allocates an array. The [observer](../../level-3/fixity-expressions/observe_move.c)
checks zero and one large moves respectively. The sum uses fixed words.
The trusted seed also keeps a second name for the selected target.
Both names see 41 after a write and only the rebound name sees 41
after `=`. The booters still reject that second binding by itself.

```sh
python3 -B workloads/level-2/sum-arguments/transfers.py build/bin/cod-seed
python3 -B workloads/level-2/sum-arguments/transfers.py build/bin/cod-booter
python3 -B workloads/level-2/sum-arguments/transfers.py build/checked/bin/cod-booter
```

See CoD v0.8.2 [payload transfer and place selection](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Storage.md#payload-transfer-and-place-selection)
and [intrinsic transfer](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Transfer.md#intrinsic-transfer).

## Readonly indexed arguments

[Indexed.cod](Indexed.cod) selects a row holding 41. The coordinate prints
71 once. The next argument prints 73, grows the storage and writes 59
to the selected row. The reader must see **71 73 59**. The
[driver](indexed.py) also checks an alternative change (**71 73 0**),
a rebind of the array (**71 73 41**) and a failed index (**71 81**).
The failure skips the next argument. A forwarded row must still read 59.

Run from the repository root after building the corresponding stage.

```sh
python3 -B workloads/level-2/sum-arguments/indexed.py build/bin/cod-seed
python3 -B workloads/level-2/sum-arguments/indexed.py build/bin/cod-booter
python3 -B workloads/level-2/sum-arguments/indexed.py build/checked/bin/cod-booter
```

The driver uses the [movement observer](../../level-3/fixity-expressions/observe_move.c)
on independently linked clients. Expect one large move for both regional
widths, and for lexical storage in the booter. The lexical seed input
has no observed move. The variants also check a borrowed array formal,
reader selection through a re-export, distinct nominal types, index type,
readonly access and [Token](Token.cod) with both parameter orders.
See [retaining an indexed row](../../../design/OwnerRelativeReferences.md#retaining-an-indexed-row)
for how a single role can serve a fixed sum and an indexed row. The
relay gives **1941** and **4119**. Changing both targets while growing
storage gives **71 73 2959** and **71 73 5929**. A failed coordinate
still gives **71 81** in either order.

The record formal in the field cases models `caps.members[i]` in
[NameResolution](../../../booter/cod/semantics/NameResolution.cod).
Changing the selected row during growth gives **71 73 59**. Replacing
the array field inside the coordinate keeps the original selection
and gives **71 73 41**. An invalid index gives **71 81**. Exercise
both row types with 32-bit and 64-bit regional positions.

Repeat the field cases through a named reference as in
[GenericBodyChecking](../../../booter/cod/semantics/GenericBodyChecking.cod).
Passing the whole array as a `ref var` formal before selecting a row
also requires reading the current array selection. The reader returns
**41** in lexical storage and at both regional widths.

[Receipt.cod](Receipt.cod) exercises the same sum formal when a case
arm lends the value it received. A separate scalar loan uses the
lexical span. The fieldless and payload alternatives must give **17 41**.
This is the call from `construction_initializer` to `optional_syntax_link`
in [ParserStorage](../../../booter/cod/syntax/ParserStorage.cod).

### Array selection through binding

Run `python3 -B workloads/level-2/sum-arguments/selection.py build/bin/cod-booter`
from the repository root. Repeat with `build/checked/bin/cod-booter` and
`build/bin/cod-seed`. The [selection clients](selection.py) check
[the original position](../../../design/OwnerRelativeReferences.md#no-address-to-offset-conversion)
through a field, ordinary input and live alias with zero, one and two
additional copies. Check the IR for access to the field at binding, the
header after the coordinate and the row in the reader.

With either regional width, changing both arrays after replacing the
field or slot gives **71 73 67 59** for a saved selection and **71 73 59 59**
for the current one. Shortening the replacement gives **71 73 41**
and **71 81** respectively. Rebinding a sole `ref var` input inside the
coordinate gives **71 73 41 59**, including the caller's read of the new row.
