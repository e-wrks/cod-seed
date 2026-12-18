# Passing a selected price calculation through bind

The private booter runs [Forward.cod](Forward.cod) through imported `(>>=)`. Construction prints 1. Calling the bound action prints 10 from the picker and 20 from the continuation. Only the separate call of the returned selection prints 30 and then 1150. Changing the continuation to discard its argument gives **1 10 20 7** with no installation of `@factor`.

This is the [#77 comparison](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7830831219) from [f6f3634](../hidden-loan/README.md). The installed controls use v0.4.0 [Monad, binding one argument](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Monad.md#binding-one-argument) and [Storage, binding access and placement](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#binding-access-and-placement). The proposed [action intermediate](https://github.com/e-wrks/cod-lang/blob/309e95e9d57b82ac642911132445d5d7b54c3bdc/design/ActionReceiverConstraints.md#can-one-intermediate-be-an-action-with-its-own-cap) and [invocation contracts under composition](https://github.com/e-wrks/cod-lang/blob/309e95e9d57b82ac642911132445d5d7b54c3bdc/spec/libraries/Monad.md#invocation-contracts-under-composition) are from draft #72 at 309e95e.

## What each compiler establishes

| Input | Observation |
|---|---|
| [Picker.cod](Picker.cod), both installed 1259b0c booters | 19:20 generic instantiation limit, including unused bind or installing 10 before use. Direct discard gives 7. Explicit join gives 1150 with 10, needs no factor when idle and diagnoses missing supply at 22:1 when invoked. |
| [Active](../../level-2/callback-transfers/Active.cod) with installed effect lists | Original, late handler and two returns through keep give 41, 42, 99. Omit the last handler and entry rejects at 23:15. Skip the last call and get 41, 42, 7. Erasing the result requirement rejects at 12:5. |
| Rebuilt f6f3634 compiler, inferred effects and ∀ declarations | Picker still stops at 19:20. Written pick in Forward stops at 30:5. Invoking join with no factor unexpectedly prints 0. This lost requirement is a baseline defect. |
| Patched private booter and its bundled monad | The migrated Picker gives 7. Explicit join now rejects the missing factor. The inferred Active controls keep the late handler behavior. Removing the historical lists removes their spelling distinction, so there is no equivalent erasure test here. Scalar MiniBind gives 20 and shipment repeats all 31 lines including explicit join. |
| Patched booter with the private Monad vocabulary | The selected Ordinary implementation runs the typed picker and continuation. The intermediate is a complete niladic action with Pricing in g. Forward also returns this action. The surrounding operation still has Ordinary. |

The second library profile stages the existing [15-line vocabulary](../native-action-bind/native/Monad.cod) and [16-line Ordinary implementation](../generic-action-architecture/native/Ordinary.cod) with the declaration spelling from [#82](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/Source.md#generic-clause-introducers). The value formal and generic body are unchanged. [cases.py](cases.py) creates source variations before compilation. The booter checks and runs each native program without a representation adapter in the client.

## Observations and limits

- A selecting factory emits 5 immediately, followed by marker 1 and two calls, each 10, 20, 7. Discard skips even a potentially throwing inner receiver. Invocation under local 10 or 2 gives 1150 or 230. With outer 10, an inner 2 gives 230 and the next direct call gives 1150.
- After a saved call, replace the field with a second selection and call again. Move the owner and update the original price to 119. Under factor 2 the saved, fresh and saved reads give **238, 74, 238**. Both owner widths recorded a large move. A further replacement with the saved value and changed prices gives 246, 178, 246. The write uses a second Pick and a field read. Directly assigning the nominal local at 38:5 stops with code 2.
- Selecting only Pricing leaves a later bind of the saved action without evidence at 40:20. Selecting its own Monad implementation under a renamed head gives 1151. That control stages a second 16-line implementation by renaming Ordinary and Bound. Removing the installation rejects even after the second bind. A different family with the same scalar result, mislabelled result, wrong owner, wrong field placement, escaping receiver, readonly write and independent bits reception all reject.
- A checked departure in pick skips the continuation. Departures in pick, continuation, invoked inner action or separately saved action run cleanup 11, 21, 31 or 31, reach handler 77 and retain pending 41. Removing the handler rejects at the invocation responsible for that departure. A mismatch in the inner checked set also rejects at bind. The picker and continuation are local methods. The operation and implementation are imported.
- The private reader stops on `cap Pricing with (@factor)` at 6:5. The test uses a nominal `type Pricing` and inferred needs. An unsupplied call rejects, including after a construction-only installation expires. **An ambient installation at use still suffices** for a continuation that invokes its input. The proposed empty Ordinary ceiling would rule out the outstanding need at the continuation. This remains open.
- The typed example writes two outer action annotations. Omitting both and passing the raw receivers to the private knowhow operation stops at 32:20 on native import selection. The bundled generic free operation admits raw receivers. Explicit witness rows on nested signatures, arbitrary invocation arguments or fresh owner roles inside the intermediate, and general nonlocal receiver bodies remain outside this patch.

## Mechanism and cost

[compiler.patch](compiler.patch) retains the family identity and invocation kind alongside the niladic result and two effect sets. The owner is compared at the use. Input and output positions share the closed action term. The checked receiver body still calls `self.next(self.first())`. A successful inner call fills a lexical locator/tag pair. The continuation consumes that selection with the live controller. A second two-word destination is needed when the continuation also returns an action. The failure edge precedes delivery. The graph stores no executable address.

An action formal with its own owner descriptor needs an extra word at entry. A receiver that already supplies the same role needs none. Treating both as a scalar send initially let discard run but failed on an actual invocation. The specialization key now records the transport distinction. Both entry shapes in one program, in either construction order, give 1150 and 230. Latent input requirements follow a separate edge from a delivered result to its receiving formal. Forwarding preserves that edge. A join invokes its result, while merely returning or discarding the result has no such demand.

Compiler costs include one extra type key per interned closed action, two UInt64 indices per operand fact, two extra UInt64 arrays of syntax length in symbol propagation and two indices plus a flag per prepared actual. In the observed seed translations the private booter's executable `.text` grew by 173,280 bytes. GNU size totals grew by 236,800 bytes, including 63,520 bytes of `.rodata` sensitive to diagnostic paths. The source directories were named base and trial.

| Linked caller | Object .text bytes | Regional requests | Requested bytes |
|---|---:|---:|---:|
| Before construction | 4463 | 3 | 32 |
| Construct only | 6443 | 4 | 64 |
| One saved result | 6635 | 4 | 64 |
| Five saved results | 7371 | 4 | 64 |
| Discard / local invocation / forward and invoke | 6431 / 6735 / 7003 | 4 | 64 |
| Two live results plus growth | 10331 | 7 | 1048680 |

The first four measurements agree for regional widths 32 and 64. The growth row includes the second receiver, second Pick and stress allocation. [observe.py](observe.py) measures reserve calls and forced moves using the existing link observers.

## Replay

From the repository root with the pinned SDK and matching installed bootstrap available, use the private build lane serially.

```sh
set -eu
h=workloads/level-3/action-intermediate
w=$(mktemp -d /ws/EvtWorks/cod-stages/action-intermediate.XXXXXXXX)
bash "$h/prepare.sh" "$w"
python3 -B "$h/verify.py" "$w"
python3 -B workloads/level-3/hidden-loan/previous.py "$w"
```

[prepare.sh](prepare.sh) reconstructs the private baseline and builds the patched booter using the same seed. Each build compares both generated C provider files with the installed bootstrap. [verify.py](verify.py) matched 396 commands across 77 positive clients and 55 expected stops, with 13 additional linked observations. It retains sources and observations under the supplied scratch path. Rejected programs leave no provider. The two later-error controls preserve the independent return diagnostic in declaration and provider modes. The prior suite matched 705 additional commands. No installation, successor self-build, production change or public library edit.
