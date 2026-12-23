# Leaving a callback through a prepared call

Run `workloads/level-2/callback-transfers/check.sh build/checked/bin/cod-booter`
from the checkout root on Linux. Substitute `build/bin/cod-booter` for the
first stage. The script checks declarations and hosted output, links the
native observers and compares each observation with its expected result.

## Which invocation leaves?

[CoD v0.4.0 explicit tail transfer](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/ResultsAndCleanup.md#explicit-tail-transfer)
uses the destination of a return. [Destinations](Destinations.cod) adds one
after calling the callback. Single braces leave the supplier and skip that
addition, giving 41. Double braces leave the callback itself, giving 42
after the addition. [Void](Void.cod) distinguishes the same two paths by
their effects.

[Guard](Guard.cod) uses a [bottom-returning here symbol](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#bottom-returning-here-symbols)
to transfer to the received alternative. Its argument 15 arrives once and
the answer is 41. The outer 99 is unreachable. [Split](Split.cod) keeps the
earlier two-step implementation, including a successful zero. In
[Reenter](Reenter.cod) the inner alternative rejects again. The restored
outer handler receives 17 and delivers 41.

| Driver | Observable order |
| --- | --- |
| [Restored](Restored.cod) | Prepare 15 under mode 2. Drain the rejecting call, wrapper and inner scope at 10, 5 and 6. Only bare `if returning` matches at 20. Under restored mode 1 the alternative prints 30 and returns 41. Cancellation returns 42 and skips 30. |
| [Discard](Discard.cod) | The full callback's defer prints 20 before leaf entry 10. Replacing the transfer with 44 skips entry. The caller adds one in either case. |
| [Replace](Replace.cod) | A caught bounds failure at 10 during replacement leaves the first call pending at 20. It enters once at 30 and delivers 41. A residual deferred failure leaves 17 untouched. |
| [Interrupted](Interrupted.cod) | A failure draining the intervening relay cancels entry. Only 17 prints. |

[Bounce](Bounce.cod) alternates a forwarded callback and an installed exit.
A final double-brace transfer either returns 41 or raises a bounds failure
caught at the original caller with 17. The [observer](../tail-transfer/observe.c)
samples stack addresses at the zero markers. Run with a 512 KiB native
stack and compare the span over 22 and 2,000,002 samples separately for
each outcome. The span covers only the sampled points.

## Surviving places

[Region](Region.cod) reads the caller's offset through the callback.
[Late](Late.cod) reads both `run.row.offset` and a previously selected
row after changing 7 to 15. The script runs ordinary and transferred calls
and forces the backing to move. [Owners](Owners.cod) lends the original
target and mutates it in cleanup. Single braces see the post-cleanup 41.
Double braces read 17 before cleanup and the receiver adds 99. Both
regional representations run in each of these clients. The same transfer
with a loan into departing storage must fail.

## Rejection during composition

[Required](Required.cod) declares the incoming requirement on a constant
operation. Constructing the action can succeed without a handler. Invoking
it requires the original symbol, even when a same-spelled symbol is supplied.
[Active](Active.cod) invokes one action under 41 and 42 before reaching
the restored 99.

[Mapping](Mapping.cod) lends `count >>= body`, mapped by `<&>`, to an
ordinary action parameter. [Counting extends Ordinary](https://github.com/e-wrks/cod-lang/blob/656d451e169c9b67ac62444f9454a0b09e6dd34c/spec/libraries/Monad.md#migration-from-v060)
and includes both the context and the rejection destination. The two methods
infer their incoming requirements. The receiving formal retains Counting.
The trial supplies the context and invoke supplies the exit. Missing either
permission rejects even idle construction under both supplies. Including
both symbols alone supplies no implementation. Replacing Counting at the
receiving formal with the old list fails at the call. Repeating the inferred
list on the two methods separately stops at the presentation with code 186
in this compiler profile. The script
instruments the [mapper](../../level-3/declarative/Map.cod) through its
generated C provider. Each normal output consists of status (0 rejection,
1 true, 2 false), body entries and the two published span offsets.

| Input | Limit | Status | Body entries | Mapper input | Span |
| --- | ---: | ---: | ---: | --- | --- |
| `2 : x` | 3 | 2 | 1 | 2 | [3,5) |
| `0:` | 3 | 1 | 1 | 0 | [2,2) |
| `4:ABCD` | 3 | 0 | 0 | none | [99,99) |
| `4:ABCD` | 65535 | 2 | 1 | 4 | [2,6) |
| `2:x` | 3 | 0 | 1 | none | [99,99) |

The span before each trial is [99,99). The first payload begins with
a space. The [Boolean action control](../monad-action-mapping/__main__.cod)
separately checks mapping false and short circuit.

The current single-brace transfer path supports direct calls and received
`here` descriptors with proved surviving inputs. Transferring owned regions,
method receivers or projected argument preparation from a group remains
outside this profile. A full callback can drain an unrepeated deferred
block. This trial uses a private colon helper and the imported mapper
from [Payload](../../level-3/declarative/Payload.cod). The archived
[outer edit](../../level-3/declarative/trials/outer.diff) also inlines
the colon operation and moves the mapper into the client.

## Receiving a deferred call

Run `python3 workloads/level-2/callback-transfers/outcomes.py` from a build
checkout with both booters, or pass one booter path. The script checks
declarations, provider generation, hosted execution and independent
Clang links from bitcode and direct objects. It uses the existing
[defer observer](../installation-scopes/observe_defer.c) to check that
both repeated records are freed. The trusted seed stops at the
bottom-returning symbol declaration.

[Deferred.cod](Deferred.cod) prints **70 71 17**. The first two numbers
identify the helper and the installed exit. The last shows that cleanup
replaced the original 91. Under CoD v0.8.2 the [here exit](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#bottom-returning-here-symbols)
belongs to the supplier. A [pending return observer](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#inspecting-a-pending-return)
must see the replacement before the caller does.

| Variation | Required observation |
| --- | --- |
| Reinstall the handler before the drain | The earlier observer and caller both see 41 after 70 74. |
| Run the helper in an intervening procedure | Both drains run in order, giving 70 71 82 83 17. The next statement printing 90 is skipped. |
| Return to the procedure draining a here formal | The earlier action prints 85 41. Seeing 41 at the caller alone misses a skipped observer. |
| Defer both calls in [Active.cod](Active.cod) | Both the stored action and the selected method keep 41 42 99. |
| Replace a pending tail or deliver a new one | Cancellation gives 70 71 17. An incoming tail gives 70 71 96 93. |
| Throw in the installed exit | The supplier's catch prints 87 even with a matching defer catch. A throw in the helper gives 88 or 81 91. |
| Evaluate read as an argument or inside a block | Departure during preparation skips 90. Delayed evaluation prints 90 first. |

See [call reception](../../../design/CallEntry.md#receiving-deferred-calls)
and [cleanup routing](../../../design/Cleanup.md#outward-returns-during-cleanup).
