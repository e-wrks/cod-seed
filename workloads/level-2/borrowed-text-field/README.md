# A stored String through a record loan

Run `--check-declarations` and `--run` on [the driver](__main__.cod)
under both `--ptr-bits 32` and `--ptr-bits 64`. Expect 41, 41, 77, 77.

The label and its spelling share an owner. The first field is a link,
so the offset of the spelling depends on the actual owner width.
The readonly `bytes` call reads the length before growth. In `inspect`
the caller supplies writable scratch in that same owner. The allocation
can move the backing while both loans are live. Check all three bytes
of the original spelling, including the NUL and the following digit.

Repeat with the [movement observer](../../level-3/fixity-expressions/observe_move.c)
using the [hosted run instructions](../../level-3/fixity-expressions/README.md)
without a source driver. Expect `result region moved` before each 41.
The last two calls cap the backing at 128 bytes. The handler checks the
unchanged scratch flag and reads the original label after refusal.

See CoD v0.3.0 [stored fields](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Storage.md#stored-fields)
and [backing movement](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Regions.md#graph-edges-and-backing-movement).

[Rebind](Rebind.cod) prints 1 twice. The saved loan still names
`A1` after the move and the installation of `b`. The caller's
`const ref key` keeps the record binding fixed while its text field
can change. The installer receives the replacement through a second
record in the same owner. It needs no allocation authority.
With the same observer expect a movement line before each 1.

[Shared](Shared.cod) receives the replacement as a String loan directly.
The [forwarding checks](../loan-forwarding/README.md) exercise both
formal orders and a split provider. Expect 1 twice after movement and
2 twice on refusal. A nonallocating owner can install an existing
same-owner spelling. It cannot construct a fresh one. A different owner
of the same width cannot supply the field.
