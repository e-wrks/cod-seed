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

## Isolated receiver experiment

This [patch](trial/compiler.patch) tests a subset of
[the draft callable views](https://github.com/e-wrks/cod-lang/blob/c69719e/spec/Calls.md#proposed-receiver-constraints-on-callable-views).
It changes only an archive extracted by the build script. It uses the seed,
providers, library and native dependencies of the 51aa61d bootstrap. The script
compares both generated provider files before linking the private compiler.
Use a fresh directory on the build volume. No worktree or installation switch
is involved.

```sh
d=workloads/level-3/action-receivers
out=$(mktemp -d)
ulimit -s 65536
bash "$d/trial/build.sh" "$out/trial"
python3 -B "$d/trial/check.py" "$out/trial/bin/cod-booter"
bash "$d/policy/check.sh" build/checked/bin/cod-booter
```

[Automatic](trial/Automatic.cod.in) contains both definitions of choose
in one CoD program. The two pairs have equal arguments, result, owner and
incoming symbol. Only the actual receiver types distinguish the signatures.
The first prints 10 then 20, the second only 10. Reversing declarations
preserves that result. The compiler associates a defining module and type
identity with a callable and checks that evidence on ordinary candidates
and on published action signatures. No code generator chooses the winner.
These overloads are local. The experiment adds two UInt64 fields per
operand fact and per action recipe, and a receiver site on the signature
syntax. It leaves runtime callable representation unchanged.

[The checks](trial/check.py) run both compiler commands. Supply case names
after the compiler to repeat selected edits. KeepProof and Alias receive
the guarantee through expose. Lost removes just the result guarantee.
The returned action remains callable in Invocation. Move captures a field,
replaces it from another checked field, forces a backing move and compares
two compositions in each of two owner widths. The new one prints 20 and
the old one 10. A direct write from the original nominal binding currently
stops even for a valid replacement. A checked stored action works.
A refused construction after 1,51,2,52 and a departing second input after
1,51,3,53 both reach 33,0. The 50 offsets are deferred cleanup. Neither
publishes the pending choice. A first departure skips the second operand.

[The grouping edits](trial/groups.py) retain the ordinary choice algorithm
and supply three concrete overloads. The resulting whole programs contain
all three signatures. Each tests all four outcomes, empty success with a
nested independent run, consumed success with false, a committed miss and
three empty misses. The two groupings on ab retain the distinct observed
diagnostics through an inline call, an inferred local and an explicitly
checked call signature. Removing just the necessary outer overload rejects.

The parser recognizes a contextual on after a signature and one named
receiver. [Function](trial/Function.cod.in) also keeps on as a binding name.
GenericLimit stops at the type variable in the relay. A plain nominal action
initializer still needs the invocation annotation. The installed monad
operator and the public API are unchanged. This trial does not implement
arbitrary applied or abstract receiver terms, a generic factory or the
proposed operator family.

## Which rules supply a retry decision?

[Heads](policy/Heads.cod) uses the [working relations](https://github.com/e-wrks/cod-lang/blob/f5ef0d1/spec/Calls.md#knowhow-relations)
on ordinary receiver records. It tests the type-level prerequisite
independently of callable storage. A single selected Decision can supply
Retry by testing the published disposition for TryRight. With Decision
selected the two policies print 11,41 and 12,0. With an explicit predicate
override, 11 disappears and the first answer is 0. With a fixed Accepted
and a right Recognizer, 12 disappears even through the constrained relay.
Omit Decision, mix the inputs or select two conflicting overrides to see
the missing or ambiguous implementation at the demand. An ordinary
catch-all would also precede derivation, so no such default is used.

The two independently bounded inputs in Conditional.cod.in and the two
Parser requirements in Two.cod.in stop at the second constraint. The
fallback here takes an already established binary decision. It cannot
prove two unary requirements. No test uses symbol sets as knowhow arguments.
