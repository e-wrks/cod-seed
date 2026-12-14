# Cleanup at a continuation

The [relay](https://github.com/e-wrks/cod-lang/blob/c4f6aaf536adbeb35b9870224290439e82a8a620/design/ExceptionControl.md#cleanup-before-a-continuation)
distinguishes call preparation, cleanup and entry. See [Explicit tail transfer](https://github.com/e-wrks/cod-lang/blob/c4f6aaf536adbeb35b9870224290439e82a8a620/spec/ResultsAndCleanup.md#explicit-tail-transfer)
and [Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/c4f6aaf536adbeb35b9870224290439e82a8a620/spec/Calls.md#incoming-bindings-and-checked-departures).

Run the drivers with `build/checked/bin/cod-booter --check-declarations`
and `build/checked/bin/cod-booter --run`.

- [Ordinary](Ordinary.cod) calls the supplier under mode 2. Its result
  is 22 before cleanup. The empty pattern matches the prepared result
  and replaces it with 99 for either value of bypass.
- [Returning](Returning.cod) prints 42, 8 and 7. The bare test matches
  a normal return and replaces 19 with 41. An earlier defer observes 41.
  Both the empty pattern and the bare test match natural void completion.
- [Unsupplied](Unsupplied.cod) omits both installations. The
  callback needs a supply at the call, so the command must reject.

## Preparing a transfer

[Relay](Relay.cod) uses `effect return k(@mode)` in the same body as
Ordinary. It prints 21 and 42. The first call prepares 2, restores the
outer 1 and enters k. In the second call the deferred return supersedes
the transfer. Run the following clients the same way.

| Client | Expected | What it checks |
| --- | --- | --- |
| [Void](Void.cod) | 1, 2 | Only the bare test matches before a void continuation enters. |
| [Scalar](Scalar.cod) | 7, 9, 2, 7, 42, 42 | Each preparation prints 7 once. Only the first callback prints 9. The earlier defer sees the replacement 42. |
| [Failure](Failure.cod) | 91, 5, 41, 3, 41, 4, 3, 5, 1 | The first fault occurs before entry. The second follows marker 5 in the callback and reaches the caller. Unhandled deferred failure prevents entry. Clearing the queue at 4 allows the last callback to run. |
| [WrongSupply](WrongSupply.cod) | reject | The local installation can supply the argument read. It expires before the callback reads the symbol. |
| [Capture](Capture.cod) | reject | The proposed callback needs the retiring relay's debt. |
| [Bare](Bare.cod), [NotCall](NotCall.cod) | reject | A callable name and an addition are invalid operands. |

## Native stack

[Depth](Depth.cod) alternates three and nine inputs and forwards the same
callback. Each pair contributes 21. A second run ends with a bounds
failure in the callback. The caller must catch it with 41 still pending.
The [observer](observe.c) wraps the booter's numeric print and samples a
local address at each zero marker, including in the callback. Link the
observer to avoid printing millions of markers. Run from the checkout
root with a private output directory in `stage`.

```sh
d=workloads/level-2/tail-transfer
build/checked/bin/cod-booter --check-declarations "$d/Depth.cod"
build/checked/bin/cod-booter "$d/Depth.cod" "$stage/depth.o"
.deps/llvm/bin/clang -O1 "$stage/depth.o" "$d/observe.c" \
    -Wl,--wrap=printf build/lib/libcod-runtime.a -o "$stage/depth"
(ulimit -s 512 && "$stage/depth")
```

Expect results 210, 21000000, 41 and 41. Each pair of runs has 22 and
2000002 samples. Compare the address spans within each pair. A fixed
span under increasing transfer counts checks the emitted code at these
sites. Its byte count depends on the build and is not a stack bound.

## Direct calls and live targets

[Mode](Mode.cod) prepares 2 under the local installation and the named
procedure reads 1 on entry, giving 21. Removing the installation of 1 must
fail. [Method](Method.cod) transfers to the selected readonly method from
[Price](Price.cod) and receives 17. [Retired](Retired.cod) must fail at the
attempt to lend a local target past the end of its owner.

The movement clients exercise 32-bit and 64-bit regional owners. Use the
default compiler width. [AfterGrowth](AfterGrowth.cod) is an ordinary call
that writes through a loan after allocating in its owner. The caller must
read 41. [Loans](Loans.cod) prints 17, 17 and 41 for each owner. The
ordinary call snapshots 17 before cleanup. Rebinding the local choice to
31 and growing the owner preserves the selected target. A write of 41
through the original loan during cleanup is visible to the transferred
reader. [SharedOwner](SharedOwner.cod) prints 41 twice. Its readonly and
allocating roles select the same owner and growth happens inside the
transferred callee.

Run with the existing movement observer to force a new backing. Expect
one movement report before each number.

```sh
d=workloads/level-2/tail-transfer
for test in AfterGrowth Loans SharedOwner
do
    build/checked/bin/cod-booter "$d/$test.cod" "$stage/move.o"
    .deps/llvm/bin/clang "$stage/move.o" workloads/level-3/fixity-expressions/observe_move.c \
        -Wl,--wrap=mremap build/lib/libcod-runtime.a -o "$stage/move"
    "$stage/move"
done
```
