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

## Establishing the result

[Missing](Missing.cod) tries to catch a missing result. In this procedure
the bare 42 is discarded. Both an empty body and this one must fail at
the declaration before the caller can run. See [CoD v0.8.2, Establishing
a callable result](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#establishing-a-callable-result).

### Declared scalar branch results

[The branch replay](branches.py) keeps the two calls from Missing and
replaces the price definition. Under [CoD v0.8.2 literal typing](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Source.md#numeric-inference-and-text-literals),
a declared Float64 result preserves **16777217 16777219** under
`default Float32`. A deferred observer recognizes the prepared results
and returns **71 73**. An earlier Float32 local, an explicit Float32
annotation or an independently inferred full scope gives **16777216 16777220**.

The [conversion rules](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Storage.md#numeric-conversions)
allow UInt32 and Float32 to meet at Float64. In the call trace
**51 81 16777217 52 81 19**, 51 and 52 identify the selected producer
and 81 marks cleanup. A nested `try` saves 17 even when its finalizer
sets the local to 7. The same check with a named `Line` preserves its
identity. Substituting `Column` must reject.

Run from a built checkout. Each booter checks declarations, provider
generation, bitcode, object and hosted execution. The replay links
both native outputs independently and requires negative cases to
leave the output directory empty. The trusted seed runs valid examples
except those using value-bearing case breaks.

```sh
python3 -B workloads/level-2/tail-transfer/branches.py \
    build/bin/cod-seed build/bin/cod-booter build/checked/bin/cod-booter
```

### Missing and replaced results

[The focused replay](missing.py) also checks a function tail, explicit
return, unconditional cleanup and explicit tail transfer. Each gives
42 twice. With `defer { if (flag) return 42 }` the first call delivers
42 and the second reaches the handler for 91. An uncalled procedure
whose only statement is an infinite loop can stay in the program.

The [procedure completion examples](../../../design/Results.md#proving-normal-completion)
vary only the body of `price`. A dead return, a discarded case value and
a return cancelled by an unconditional case break all require a diagnostic
at the declaration. A conditional break in `finally` gives **91 42**.
An inner case break resumes the protected body before the outer cleanup,
giving **71 78 91 71 78 42**. Both orders of two catches check that only
the selected handler can deliver a result. An intervening finalizer can
still return first, giving **42 91**. The unselected arm of a literal
conditional must still pass operand checking.

Run from the build checkout. Each booter checks declarations, providers,
bitcode, object and hosted execution. Rejected clients must leave the
output directory empty. The replay links both emitted forms separately.
The trusted seed links only the supported positive controls, excluding
explicit tail transfer, the scan examples and case breaks with payloads.

```sh
for driver in build/bin/cod-seed build/bin/cod-booter build/checked/bin/cod-booter
do
    python3 -B workloads/level-2/tail-transfer/missing.py "$driver"
done
```

### Evidence for an omitted void result

[The omitted-result replay](omitted.py) calls `choose(false)` and
`choose(true)` separately. Each normal completion prints 17 or 19.
Each caught bounds exception prints 71 or 73. The caller prints 91 last.
Under [CoD v0.8.2, Establishing a callable result](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#establishing-a-callable-result),
the caller's use cannot supply the missing contract.

| Body of `choose` with `T` denoting the throw | Omitted result | Written `-> void` |
| --- | --- | --- |
| `while (true) { T }` | Refuse at the head | 71 73 91 |
| `while (flag) { T }` | 17 73 91 | 17 73 91 |
| `try { return } finally { T }` | Refuse at the head | 71 73 91 |
| `try { T } finally { return }` | 17 19 91 | 17 19 91 |

A `continue` reaches the test again unless cleanup replaces it.
A replacing `return` or a break to the outer loop gives 17 19 91.
An inner loop or case break can only reach the next statement inside
that outer loop. The replay puts another throw there to expose a wrong
exit. A separate pair checks that only a catch inside the cleanup can
resume the suspended return.

Use the same three drivers as above with `omitted.py`. Only the booters
check refusals. The replay includes unused definitions so a nonterminating
loop or recursion never needs to run. The original seed comparison
keeps its eight exclusions for compatibility. Seven now work on
the seed. The discarded scalar procedure tail still needs a written
result for translation.
The following replay checks dependent calls on all three drivers.

### Pending void calls

Run [void_calls.py](void_calls.py) with the same three drivers.
The first caller binds an integer from a case expression and then
returns. Both calls finish and the only print is **91**. Replace one
integer by a return and the following statement by a throw. The observer
now prints **71 19 91**. With two integer arms and the same throw, the
producer needs a result contract. A return from a child scope alone
cannot establish one for its caller.

The [pending call checks](../../../design/SemanticGraph.md#pending-call-results)
cover prefixes, returned calls, discards, branches and deferred calls.
A helper with an independent case or try arm breaks a cycle in either
declaration order. Removing that evidence must stop publication.
Two arguments print **17 19** in order and the callee prints **36**.
In `ScalarDiscard`, `leaf():void` discards the inferred `UInt64`.
The caller prints **91**. Receiving that same result as a Boolean must
fail at the use.

### Inferring scalar results

Run [inferred.py](inferred.py) from a built checkout using each driver.

```sh
python3 -B workloads/level-2/tail-transfer/inferred.py build/bin/cod-seed
python3 -B workloads/level-2/tail-transfer/inferred.py build/bin/cod-booter
python3 -B workloads/level-2/tail-transfer/inferred.py build/checked/bin/cod-booter
```

The [result rule](../../../design/Results.md#inferring-scalar-results-from-normal-completion)
applies to a definition even when no one calls it. Compare 54 pairs
with and without a written contract. Both booters must agree across
declarations, providers, hosted execution and independent bitcode and
object links. The trusted seed skips both partial-return spellings.
The booters must print **42 91** there.

- When both `price` and `leaf` omit their results, `tag(leaf())` selects
  **1** for `UInt8` and **2** for `UInt64` in either declaration order.
- The joined `UInt32` and `Float32` values must select the `Float64`
  overload. Preserve **16777217** without rounding it through `Float32`.
- A deferred replacement of `7:UInt32` by `9:UInt64` gives **9 9**.
  A pattern requiring `UInt32` must fail at the pattern. The binder
  alone supplies no evidence.
- A recursive arm needs an independent delivery. Compare both arm
  orders with an unused self reference and an unreachable anchor.
  Refusals must leave the output directory empty.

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

## Delivery and cancellation

| Client | Observation |
| --- | --- |
| [Prepared](Prepared.cod) | 1, 2, 3, 4, 5, 11 then 1, 2, 4, 91. A failing second operand skips the last argument and entry. |
| [Checked](Checked.cod) | The preparation fault returns 91 from the relay's catch. A fault at entry leaves 41 in the caller. [Uncovered](Uncovered.cod) omits the required throws clause and must reject. |
| [Values](Values.cod) | A normal result binds 31 in three patterns. During transfer only marker 2 precedes the final 31. |
| [Target](Target.cod) | The ordinary return prints 1, 41, 3, 4, 5, 47. The transfer prints 5, 47. In each case growth moves the second loan's target before delivery. The caller writes 47 through the result. |
| [Patterns](Patterns.cod) | A null result prints 1, 2, 4, 5 during cleanup. Pending calls show only 5 before entry marker 6. Replacement by null restores all four markers and suppresses entry. The caller prints 9 for absence and 17 for presence. |
| [Absent](Absent.cod), [WrongOwner](WrongOwner.cod) | Reject a nullable result in a required position and a different role even with coincident actual owners. |
| [Preserve](Preserve.cod) | A fault caught inside finally preserves the transfer for 3, 4, 1, 7, 17. A replacement return yields 4, 2, 42. |
| [Escaped](Escaped.cod) | A fault escaping finally cancels entry. The outer catch, continuation and ordinary void completion print 3, 4, 5. |
| [ReplaceFault](ReplaceFault.cod) | An attempted replacement in defer fails during its own cleanup. Recovery prints 3 and the original call still delivers 17. |

[Release](Release.cod) reads a scalar before the scratch owner leaves.
Link the [release observer](release.c) to see cleanup on delivery,
replacement, a residual deferred failure and replacement with the
failure still pending. Expect `release 5 17 release 42 release 41 release 41`.
The first 5 marks the sole entry.

```sh
d=workloads/level-2/tail-transfer
build/checked/bin/cod-booter "$d/Release.cod" "$stage/release.o"
.deps/llvm/bin/clang -O1 "$stage/release.o" "$d/release.c" \
    -Wl,--wrap=cod_lang_region_release build/lib/libcod-runtime.a -o "$stage/release"
"$stage/release"
```
