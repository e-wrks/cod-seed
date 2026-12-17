# Can two tree loans share an owner?

[Compare.cod](Compare.cod) calls the same saved reader twice. On the first call the cache lends a tree. On the second the cache rejects empty and the fallback lends another tree. The consumer `sameAtom` requires both loans in one O.

**One choice signature suffices in this comparison.** If both public results promise X, the collected bound contains just X. Two different trees at 41 and 43 compare false. Change the second atom to 41 and they compare true while target identity stays false. Widen only b's promise to X or Y and the checker can no longer admit the independent receipts, even with the same implementation.

This is [private evidence for #77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7817996479). There are three separate observations.

1. The ordinary private booter at 35157c2 supports actual readonly receipts and has earlier stops on the proposed declarations.
2. A separate CoD front end checks the bounded declaration slice. It specializes accepted clients for a closed pair of live targets. A private booter with an identity comparison patch checks and runs that ordinary CoD.
3. A finite model enumerates the equality cases. It supplies no decisions to either compiler.

## Replay

Use the primary Linux x86-64 checkout with its existing SDK and 1259b0c runtime and provider objects. Reserve one private build lane. From the repository root run

```sh
set -eu
h=workloads/level-3/singleton-choice
work=$(mktemp -d /ws/EvtWorks/cod-stages/singleton-choice.XXXXXXXX)
bash "$h/prepare.sh" "$work"
bash "$h/verify.sh" "$work"
```

[prepare.sh](prepare.sh) rebuilds the [stored-action private baseline](../stored-action/README.md) from its historical inputs. It builds the second driver with [identity.patch](identity.patch) and translates the separate [checker](checker/__main__.cod) with that baseline's trusted seed. [io.c](checker/io.c) only handles byte I/O and the link configuration. Both booters' generated providers match the primary files. No public installation or checked successor build is involved. Asking the baseline booter itself to check the separate checker stops at the Reader formal at 21:11 on product storage.

Try the following calls using the same workspace. Use `--lower` in place of `--run` to read the entire ordinary CoD program that will execute.

```sh
bash "$h/run.sh" "$work" "$h/Compare.cod" 11001101 --run
bash "$h/run.sh" "$work" "$h/Compare.cod" 11011101 --run
bash "$h/run.sh" "$work" "$h/Guard.cod"   12011101 --run
sed '/if (A is not B)/d' "$h/Guard.cod" > "$work/Wide.cod"
# This fails on the independent receipts even though both actual trees are in X.
if bash "$h/run.sh" "$work" "$work/Wide.cod" 11011101 --check-declarations; then exit 1; fi
```

The eight digits select test inputs, outside the language. From left to right they are the two actual placements (1 for X, 2 for Y), reuse of the first target, equal initial atoms, the cache schedule, the fallback schedule, a write of 43 to the original first tree between calls, and the loan path. A cache schedule from 0 to 3 gives that many hits before the driver invalidates the cache. The fallback can reject empty (0) or succeed (1). Either producer can commit failure (8) or throw Fault (9). Loan path 1 uses two prepared readonly loan actions, 2 adds forced growth, and 0 uses an ordinary loan-returning function.

## Where the proof comes from

The ordinary storage control follows [v0.4.0 Calls, Callable selection and storage](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage). The governing comparisons are [#81, collecting producer bounds](https://github.com/e-wrks/cod-lang/blob/ffe3bee4b7342f3e83b8b87eadc04577b301615f/spec/Calls.md#collecting-producer-bounds), [#72, forwarding the invocation contract](https://github.com/e-wrks/cod-lang/blob/153992d34e121506a3c9257fb26959fb15ce1bb7/design/ActionReceiverConstraints.md#forwarding-the-invocation-contract), [receiving and testing an owner](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/ResultsAndCleanup.md#receiving-and-testing-an-owner) and [#82, generic clause introducers](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/Source.md#generic-clause-introducers).

The checker reads one signature for choice, a written relay for that same result shape and the body of compare. It uses the private scanner with a local recognition of ∃. It checks result mode, repeated type and role uses, the fresh result binder at each occurrence, the collection name and the fixed Parsing, Fault and receiver roles. Only the type and grammar are public slots. `(<|>)(a,b) where [Tree,g]` and reversed labels work. Naming the set, a third slot, duplicate labels, a wrong nominal or an unrelated receiver owner fails. The declaration slice fixes the two outer roles X and Y. The nonempty possibilities are X, Y and both. The union is independent of operand order and duplicates. The helper consumes and returns that same bound. It has no authority to narrow it.

A receipt site names a single actual owner. Aliasing x copies that identity. Invoking even the same saved selection again creates a new one. The checker uses only the declarations and the surviving equality fact when admitting the call. It reads driver settings **after** this check. The link step separately verifies each implementation belongs to its declared bound. No program is emitted on failure.

* [Guard.cod](Guard.cod) returns false early on different owners. Only the continuing path may compare the two receipts. This consumer asks for both shared ownership and equal atoms.
* Omitting the guard gives an unproved requirement at 19:24 and notes at 17:31 and 18:31. Inverting the guard proves inequality on the continuing path, which gives a distinct error.
* Add a third reception after the guard. Replacing y by z fails at 21:24 and identifies A and C at 17:31 and 20:31. A later independent typed return still reports at 23:33. The original comparison of x and y remains valid. Two cache hits followed by a fallback in Y witness that the third receipt can differ.

[check.py](check.py) runs the same inputs in declaration checking, provider generation and hosting. Per command it checks 19 native controls at the baseline, 25 in the identity build and 92 separate front-end cases (60 executions and 32 expected stops). It checks that rejection leaves no provider files. The checker handles a single block of the form shown, up to two explicit relays, up to three receipts and one early exit. Its recovery control accepts a following simple typed return check. The limits are 8,192 bytes and 512 token slots including the end marker. It does not infer a structural pack or parse arbitrary procedures.

## What executes

[Support.inc](Support.inc) has a single ordinary operator factory. It takes two actions, builds a Pair in g and returns a typed selection. Pair calls the first action once and calls the other only on empty rejection. The backend uses prefix operator invocation and [the imported relay](Identity.cod). The public T has specialized to Tree. The physical selector returns a UInt64, so the native factory has only its owner argument. The implementation uses explicit closed outcome codes for empty rejection, one of the two loan slots and committed failure. These are separate from tree atoms and the final Boolean. This tests a niladic choice without input consumption, general parser recovery or new dynamic installations.

Each successful branch immediately invokes its own live readonly loan action and holds that selected target across later calls. The target actions use the private library's `pure[ref Tree]` in the corresponding actual tree owner. The link driver constructs them while it has authority there. The grammar itself allocates only in g. Its fields hold the existing locator and executable tag. The driver can route both successes to the same tree or two different trees, and can place the second tree in X or Y. The discriminator alone establishes neither owner nor target identity.

The patch compares owners of ordinary loan formals through their runtime controllers. It compares present product targets through the ordinary resolved target path. On this closed driver the two separately allocated regions are distinct. In a split branch the guard returns before the shared-owner call, so specialization can omit the unreachable call. The accepted comparison actually calls `sameAtom` with the live loans. A between-call write changes its result. [measure.sh](measure.sh) also forces and observes two large moves, in X and g, while x remains live, at each of 32 and 64 bits in those two regions.

| Observation | Output |
| --- | --- |
| Distinct trees in X, atoms 41/43 | 70 1 1 2 1 0 0 |
| Distinct trees in X, atoms 41/41 | 70 1 1 2 1 0 1 |
| Both children reach the very same target | 70 1 1 2 1 1 1 |
| Alias of the first success, wide promise | 70 1 1 1 1 |
| Guard, second tree in Y, equal atoms | 70 1 1 2 0 0 0 |
| Guard, two hits then Y, compare the first two | 70 1 1 1 1 1 2 0 0 1 |
| Empty failure of both after the first success | 70 1 1 2 80 0 |
| First child commits | 70 1 81 0 |
| Fallback throws after the first success | 70 1 1 2 90 91 0 |

70 follows preparation. 1 and 2 mark actual child entries. A successful pair then prints owner equality, target identity and the final Boolean. A third binding adds two identity observations for x and z before the result. 80 and 81 mark the two rejection paths. A checked throw runs the child's cleanup (90) before the handler (91). On those exits the final zero comes from the driver, with no consumer entry.

## An alias between invocations

Replace the second reception in Compare with the following line and compare x with z.

```cod
    const ref y = x; const ref z:const Tree in C = saved();
```

There are three bindings but only two invocations. At [719882b](https://github.com/e-wrks/cod-seed/tree/719882b3e4874c583b66112a1ca56516b53dd28f/workloads/level-3/singleton-choice) the driver used the binding position to schedule cache invalidation. It skipped the one-hit invalidation and invalidated early on the two-hit schedule. The corrected driver tracks successful calls separately during lowering. The alias keeps x's actual target and owner and advances only the binding position.

| Driver | Comparison | At 719882b | Corrected trace |
| --- | --- | --- | --- |
| 11001101 | Compare x,z | Two hits, true | 70 1 1 1 1 2 1 0 0 |
| 11002101 | Compare x,z | Fallback, false | 70 1 1 1 1 1 1 1 |
| 12011901 | Wide b, compare x,y | Skipped throw | 70 1 1 1 1 2 90 91 0 |
| 12012901 | Wide b, compare x,y | Unexpected throw | 70 1 1 1 1 1 1 1 |

The two observations after the first child are owner and target identity for x and its alias. When z succeeds the next identity observations compare x and z. With the wider promise the required invocation of z still takes place even when only x and y are compared. Changing that consumer to x,z fails at 19:24, with notes at 17:31 and 18:48. The independent return error remains at 21:33 and there are no provider files.

The original 42 successful lowerings and 29 diagnostic outputs matched 719882b byte for byte. The new movement check grows X and g after x is received, then updates the original tree to 43. The alias still identifies x, and the fallback supplies a different tree at 43. Both widths gave two observed moves and a true comparison.

Run the four cases directly with the workspace from Replay.

```sh
sed 's/const ref y:.*/const ref y = x; const ref z:const Tree in C = saved();/;s/sameAtom(x, y)/sameAtom(x, z)/' "$h/Compare.cod" > "$work/Between.cod"
sed '/if (A is not B)/d;s/const ref y:.*/const ref y = x; const ref z:const Tree in C = saved();/' "$h/Guard.cod" > "$work/Unused.cod"
for schedule in 11001101 11002101; do
    bash "$h/run.sh" "$work" "$work/Between.cod" "$schedule"
done
for schedule in 12011901 12012901; do
    bash "$h/run.sh" "$work" "$work/Unused.cod" "$schedule"
done
```

## Costs and first missing evidence

| Closed program | Source lines | Written invocation sites after lowering | Object text bytes |
| --- | ---: | ---: | ---: |
| Alias | 72 | 1 | 18,459 |
| Two calls, direct | 93 | 3 | 23,979 |
| Two calls, two relays | 94 | 3 | 24,027 |
| Two calls, two relays and intervening alias | 100 | 3 | 26,571 |
| Two relays with ordinary get instead of loan actions | 90 | 3 | 22,571 |
| Two relays and guard | 98 | 3 | 25,483 |
| Guard and third call | 152 | 7 | 40,571 |

These are Linux x86-64 measurements of whole generated callers. Each includes 36 lines of support. The application body in Compare has five statements. The separate checker executable grew from 224,785 to 225,361 bytes of text (+576). Private driver text goes from 129,286,879 to 129,341,343 bytes (+54,464). Each prepared Pair retains two existing 16-byte action fields. Preparing the two target actions additionally uses two same-owner holders (one on the shared-target control). The ordinary get comparison needs neither holder. A path calls the saved reader once per independent reception. Both two-call programs with relays have three generated call sites. The extra observations and alias binding add 2,544 bytes to the complete two-call program. Duplicating the continuation generates 1, 3 and 7 call sites as the number of independent receptions grows. There is no throughput conclusion.

The direct native limits are reproducible without the checker.

* [Atoms.cod](Atoms.cod) gives 0, then 1 with equal atoms. A split-owner ordinary call fails with code 6. An alias of the newly constructed product stops separately at 11:5. An alias of a returned ordinary loan or a selected action loan works.
* [Selected.cod](Selected.cod) makes two real niladic receptions. Naming an existing X works. A new owner A stops at 16:31. A bounded result stops at 15:25, and [the literal proposal](Prefix.cod) stops on ∃ at 1:1. Both private drivers retain these stops. [Factory.cod](Factory.cod) stops at the immediate Pair return at 29:5. Binding the typed action before returning succeeds.
* A single hidden leaf capable of selecting an arbitrary, previously unavailable target in X or Y on each invocation exceeds the closed link proof. The current loan call in `invoke_action_view` resolves the returned locator against the receiver controller. It has no independent result controller. General dispatch would need the selected loan's actual owner and target to travel together, plus a checked reception identity and a lifetime proof across all possible owners. No transport or owner-opening syntax is adopted here.

[model.py](model.py) independently enumerates the 15 partitions. All 3,375 pairs admit aliasing, 549 force a common owner on separate successes. Of 44,187 triples, 17,171 have equal first and second owners and 9,938 of those allow a different third owner.
