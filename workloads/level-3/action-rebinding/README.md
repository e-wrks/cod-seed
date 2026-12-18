# Two orders around a change of quote

The private inferred booter prepares both orders without a quantity. At three units the first order gives **22** and the second gives **52**. Updating the original receivers from 7 and 17 to 11 and 19 gives **34** and **58** on the same orders. The first plan keeps its selected receiver and reads the new price when called.

[Orders.cod](Orders.cod) and [Idle.cod](Idle.cod) are the two inputs from [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7833187604). The comparison uses [#72 at 8ea7fa3](https://github.com/e-wrks/cod-lang/blob/8ea7fa3a14c40abe1bd418339ad26a508cf06283/design/ActionReceiverConstraints.md#what-does-rebinding-a-local-action-require) with v0.4.0 Calls §§ [Callable selection and storage](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage) and [Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#incoming-bindings-and-checked-departures).

## When each input is due

| Caller | Earlier observation | Private correction |
|---|---|---|
| Two orders with local replacement | Installed pair stops at 21:5 with code 7. Inferred afbe6ad stops at 27:1 for missing units. | 22, 52 |
| Replace x and stop without calling | d234833 and afbe6ad stop at 19:1 | Marker 2 alone |
| Replace x, install three units, call x directly | Both earlier inferred builds require units too early | 51 |
| Install two before replacement and three at the call | 51 | 51 |
| Fresh local or field write followed by a fresh read | 22, 52 on both installations | 22, 52 |
| Call second with two units then first with five | Fresh and field controls give 35, 36 | 35, 36 |
| Three units outside, five inside, restore three | Fresh and field controls give 22, 86, 52 | 22, 86, 52 |

After a replacement in a nested scope, the earlier saved selection and both plans give 21, 22 and 52. A direct call of x gives 51.

The inferred profile uses the same [source conversion](../nested-forwarding/cases.py) as [three stops](../three-stops/README.md). For Orders this removes the four earlier incoming clauses. Idle already uses that spelling. Both binds are actual imported operations. A marked run prints 1 and 2 before entering either receiver. It then prints 7, 40, 22 and 17, 40, 52. Here 40 marks the fee. Calling either plan without a current supply fails even if an earlier installation covered the write and expired.

The wrong-owner, Boolean-result and added-checked-exception writes all reject on the right operand even if x is never read again. In declaration and provider modes the checker also reports the independent later Int64 return, retains incomplete status 8 and produces no providers. Hosting stops at the write.

## A call during assignment

In [the catalog](../three-stops/Nested.cod), x initially selects away. Reading home into x gives markers 1, 2 with no market call. Assigning `x = chooseMarket()` requires market even with no later use. Market alone gives 1, 9, 2. Calling x adds 10, 3 and requires tier. Calling the resulting quote adds 115, 1150 and requires units. A saved away selection still produces 750. The complete schedule with both explicit joins gives 551, 751, 1191.

A checked market departure prints cleanup 29, handler 66 and pending 41. The old selection still gives 750. A failing Catalog cleanup after preparing the replacement prints 29, 30, handler 91 and 41, then gives 750 as well. Successful delivery gives 42 and 1150. Omitting the right-hand call's handler rejects at 84:13.

**A second missing check.** Give home a separate quote that reads @extra while away reads @units. Supplying tier early isolates the older check on the assignment. At afbe6ad the home quote printed 14 and returned 0 without @extra. The correction rejects that missing supply. Supplying 5 gives 70. The first two decisions alone need no @extra. A separate read from the original away field still gives 750 without @extra. The joined path checks the extra input too.

## Implementation and boundaries

[compiler.patch](compiler.patch) changes two CoD files in the private build.

- The incoming-symbol pass used the action declaration link for both invocations and assignment destinations. The completion check tells whether operands can complete. The checked invocation classification tells whether the selection is actually called. The right operand has its own checked event and retains its own supply scope.
- Operand checking keeps a separate local source for the remaining delivery of a nested selector. The local declaration identifies its first invocation and the binding site identifies the next. Both initializer and replacement connect their remaining demands there. This uses the existing operand facts and delivery edges. Propagating into the initializer's field would also have charged a later independent read of away for home's @extra. Failed compatibility checks feed the existing recovery path.

The trial preserves the existing receiver, owner and invocation tag through lowering. The runtime writes a new local selection only after successful evaluation. No extra runtime dispatch or graph storage was added.

**Conservative limit.** The checker combines possible needs at a mutable local. With different receivers using @units and @count, supplying both gives 22 and 35. Invoking only first or an alias saved from x still requires both, even when the later write cannot affect that saved target. A separate read from r.item still gives 21 with units alone. The replay retains these stops. No general cap rule, flow-sensitive inference across arbitrary writes, ordinary try repair, public library edit or installation is part of this comparison.

## Measurements

| Two-order source | Lines | Object .text bytes | Regional requests | Requested bytes |
|---|---:|---:|---:|---:|
| Fresh binding | 27 | 8547 | 7 | 113 |
| Field write and read | 28 | 9059 | 7 | 113 |
| Local replacement | 27 | 8531 | 7 | 113 |

The reference and trial agree on the first two rows. The trial compiler's .text grows by 25,584 bytes at the same build settings. Diagnostic paths affect .rodata. In the growth controls an extra regional request moves the backing before the price writes. Each of the three order forms gives 22, 52, 21, 33, 34, 58 at both regional widths. The two catalog growth runs retain the three totals. All eight growth runs observed one large move each.

## Replay

Use the repository root, the installed 1259b0c pair, the matching SDK and a free private build lane. [prepare.sh](prepare.sh) builds the private seed and inferred booters serially with provider comparisons. Keep the scratch directory until the observations have been reviewed.

```bash
set -eu
h=workloads/level-3/action-rebinding
w=$(mktemp -d /ws/EvtWorks/cod-stages/action-rebinding.XXXXXXXX)
bash "$h/prepare.sh" "$w"
python3 -B "$h/check.py" "$w"
python3 -B "$h/previous.py" "$w"
bash "$h/intermediate.sh" "$w"
python3 -B "$h/measure.py" "$w"
size -A "$w"/{reference,trial}/build/bin/cod-booter
```

[check.py](check.py) runs 828 commands, including recorded baseline stops. [previous.py](previous.py) repeats 879 two-layer and 264 three-stop commands. [intermediate.sh](intermediate.sh) repeats 273 action-intermediate commands. These **2,244 commands** cover declaration checking, provider generation and hosted execution. All rejected providers must leave an empty output directory. The 13 [linked observations](measure.py) are separate. There is no successor self-build.
