# Choosing how two actions compose

This workload tests [receiver evidence](https://github.com/e-wrks/cod-lang/issues/71)
and [library policy](https://github.com/e-wrks/cod-effects/issues/27).
The installed controls run on [51aa61d](https://github.com/e-wrks/cod-seed/tree/51aa61d)
under [v0.4.0 Calls](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage).
Neither draft is required by these programs.

From the repository root, with cod-effects at a sibling checkout containing
[the pinned comparison](https://github.com/e-wrks/cod-effects/tree/51729d5/papers/examples), run

```sh
d=workloads/level-3/action-receivers
for tool in build/bin/cod-booter build/checked/bin/cod-booter; do
    bash "$d/pair.sh" ../cod-effects "$tool"
    bash "$d/controls.sh" "$tool"
done
```

## Which Pair can run?

[The matrix](pair.sh) checks declarations and hosting for every row.
An entry of 10 or 20 means just that leaf ran after the first six
observations. The inferred binding is `action combined = pair`.
The written one adds `:[-> bool] from (@print) in g`.

| Receiver and binding | first | second | invoke_first(self) | parse(self) |
| --- | --- | --- | --- | --- |
| Short, inferred or written | 10 | 20 | 186 | 186 |
| Explicit owner, inferred | profile limit | profile limit | profile limit | profile limit |
| Explicit owner, written | 186 | 186 | 10 | 10 |

The short form enters the generic receiver path. At this revision
[stage_receiver_method](https://github.com/e-wrks/cod-seed/blob/51aa61d/booter/cod/semantics/GenericInterfaces.cod#L3335-L3345)
can discard unrepresented invocation terms. The explicit owner gives
the placement-only product a checked ordinary body. That binding needs
a written signature. The ordinary reader can itself encounter unexpected
extra invocation terms for the direct field cases. These are compiler
limits. The [nominal report](../../level-2/nominal-action-arguments/__main__.cod)
differs. It runs and retains 171080 and 171099, but declaration checking
stops at 48:19. Replacing just file() by its unbound call moves the error
to 49:12. Replacing both calls makes both commands pass.

## What a parser invocation needs

[Explicit](Explicit.cod) uses a factory that receives two actions, stores
them in one Pair and returns a typed action on that receiver. The policy is
explicit. The first parser succeeds with false and only 10 is printed.

[Grouping](Grouping.cod) uses the three leaves from
[Branches](../declarative/Branches.cod) on `ab`. Each invocation of a
constructed Choice runs the existing ordered_choice around its children.
Each child finishes before the parent sees its outcome. A failed parser's
Boolean is ignored. One grammar is used with two fresh runs, first 32-bit
then 64-bit. Each invocation commits at cursor 1 after three leaf visits.
The left grouping reports r at 1 and the inline and named right groupings
both report ! at 2, matching [Grouping.hs](../declarative/Grouping.hs).
The pinned ParserGrouping.sh observes r at 1 for all three original
Boolean action trees and ! at 2 only with a separate outer choice.
