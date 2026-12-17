# Explicit owners on a declared action

The second call in [Third.cod](../scoped-unification/Third.cod) can specify only the tree destination, `read(two) where [n2 -> N]`. The input view supplies the source and scratch roles. The same receiver then parses from the second source with the first session and tree. The three invocations must preserve two [0,1) copies and the new [1,2) interval. Updating the second tree changes the observed target to 43 without changing either saved interval.

This is a private comparison from [f0687ea](../integer-zero/README.md) for the [#77 review](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7808545196). It tests the proposed [#72 Calls § Explicit arguments of an action invocation](https://github.com/e-wrks/cod-lang/blob/00a86a70215c0b000d4412530a77717a910a2b26/spec/Calls.md#explicit-arguments-of-an-action-invocation). The ordinary comparison follows [Calls § Declaration and call clauses](https://github.com/e-wrks/cod-lang/blob/00a86a70215c0b000d4412530a77717a910a2b26/spec/Calls.md#declaration-and-call-clauses). There is no installation or adoption step.

## Which clause belongs to the call?

[compiler.patch](compiler.patch) retains the existing public binder list on the local action. The declared list fixes the count independently of the inferred owner equations. Each formal appears once, regardless of how many components use it. The selected receiver, its owner G and the capability stay outside the list. Binding still checks the private method by the input roles and the dependencies of the result. A call checks the public labels and compares each explicit owner with the current call's substitution.

The ordinary and invocation paths share the explicit argument walk. Only invocations with more than one exposed role require a label on every actual. The checker retains the offending actual or label in the rejected application so that the immediate and recovered diagnostics point to the same site. A first comparison kept only the immediate location. For a stale owner on the back call in Roots, hosting then blamed 32:40 but the declaration commands pointed to 32:19. The private diagnostic object supplies the new missing-label text.

| Caller | Observation |
| --- | --- |
| [Closed](Closed.cod) | No invocation binder. Omission gives 41. A clause hits the existing unconsumed-clause rejection. |
| [Single](Single.cod) | One fresh owner. Inference, `[scratch]` and `[scratch -> N]` give 41. G is unavailable. |
| [Roots](Roots.cod) | The [original input](https://github.com/e-wrks/cod-lang/issues/77) changes only the back clause to `[b -> L,a -> R]`. It gives 41. The historical `[b,a]` now fails at b, 32:40. A labeled first actual followed by a positional second fails at the second actual. |
| Shared owners | Two exposed binders still require labels when both denote a. One declared L used in both components accepts a single positional owner. The three-role reader also retains three roles when all denote p. |
| Private permutation | The Step method's private V,G,U order and G,U,V both work. Reversing only the public or private output dependencies fails at binding, even unused or invoked only on shared owners. Reversing both and the observations gives 41. |
| Ordinary fee | The renamed fee still accepts positional owners and reversed labels, giving 1731, 60, 3143. |

A separate direct receiver control in [TypedView](../action-invocation-and-dispatch/invocation/TypedView.cod) replaces `read(it)` with `parser(it)`. That call gives 41. Adding `where [g,s,p,n]`, `where [n -> N]` or all four labels hits the same generic profile limit at 36:19 on both stages. The action rule does not settle those explicit direct calls.

## Storage boundary

[Replaced.cod](Replaced.cod) adapts the concrete receiver field in [Saved.cod](../action-invocation-and-dispatch/invocation/Saved.cod). Each read has an explicit local action annotation. The old selection advances by one and the new selection by seven. The first cursor goes 0 → 1 → 8 and the second 5 → 12 → 13. The second action exposes X,Y,Z despite the implementation using S,P,N. The source update remains visible through the first result, and updating the second tree changes the returned value to 59. The old WholeSig import stays a source rejection.

[moves.sh](moves.sh) varies only the three affected owners. It forces one large move of G after replacement and before the fresh read, then moves the second tree owner and the first source owner after the calls. The observer checks relocation independently of the CoD assertions. The 32-bit and 64-bit runs each recorded three large moves and returned 59.

**Invocation through a declared action field remains unsupported.** The scope experiment is a separate patch on the baseline. It only gives a field annotation the same temporary binder scope as a local action. It is never combined with the label patch.

| Source | Baseline and label trial | [Scope only](scope-only.patch) |
| --- | --- | --- |
| [Field](Field.cod), three-line declaration | 3:22 | Accepted |
| [Slot](Slot.cod), one view input, scalar result | 11:22 | 19:22 at construction, even with the call removed |
| [Store](../action-invocation-and-dispatch/limits/Store.cod) | 25:22 | 37:22 at construction |
| [Stored](Stored.cod), paired replacement attempt | 26:22 | 38:25 at construction |

The field annotation stops in NameResolution.resolve_action_type before a caller can use its labels. Opening that scope exposes the next limit at generic product instantiation. GenericInterfaces.append_action_type writes slots and terms without a scoped invocation binder map. OperandChecking.check_stored_action_call expects at most one scalar or numeric brand input and places a borrowed record result in the receiver owner. It cannot pass the lexical view slots or identify S and N independently. Actual field delivery would require retaining that public map and checking it at every write, projecting it on reads and passing the view and result destination through stored dispatch. The concrete field control establishes no such support.

## Replay

Use the existing Linux x86-64 primary SDK and 1259b0c build artifacts. Set `prior`, `scope` and `trial` to three unused private paths. Run the builds serially from the primary checkout. Keep the prior sources and seed until both other builds finish. Each private build compares both generated provider files against the primary build.

```bash
ulimit -s 65536
h=workloads/level-3/action-invocation-labels
bash workloads/level-3/integer-zero/build.sh "$prior"
bash "$h/build.sh" "$prior" "$scope" scope-only
bash "$h/build.sh" "$prior" "$trial"
tool="$trial/build/bin/cod-booter"
python3 "$h/check.py" "$prior/build/bin/cod-booter" --variant baseline --jobs 4
python3 "$h/check.py" "$scope/build/bin/cod-booter" --variant scope-only
python3 "$h/check.py" "$tool" --jobs 4
bash "$h/regressions.sh" "$tool"
python3 workloads/level-3/explicit-call-admission/check.py "$tool"
```

[check.py](check.py) checks declarations, C provider generation and hosted execution with independent temporary inputs. Rejections require a located diagnostic and an empty provider directory. [regressions.sh](regressions.sh) keeps the earlier scoped driver's inputs and changes one expected outcome for the former positional invocation `[n,s,p]`. Two former code 9 checks now require the distinct duplicate and unknown label messages. The ordinary positional sender and public requirement calls keep their original expectations. The earlier source pins are unchanged.

## Verification

The baseline matched 68 cases per command, the isolated field experiment 10 and the label trial 74, including expected failures. Third returned 43 with inference, only N and all six named orders. The negative cases include a positional owner whose value would otherwise disagree with its inferred role. The missing-label diagnostic wins at the written owner. Roots retained distinct targets after mutation. The declaration commands can continue and report incomplete checking with status 8. Hosting can stop at the first error. The generated provider files for the compiler itself matched in all three builds.

The prior scoped suite matched 139 cases per command, including the later independent return failure and loans after scratch closed. Its linked controls recorded four, four and one large moves. The ordinary fee and call-clause suites matched 149 and 228 cases per command respectively. The baseline and final private driver objects had 128,437,327 and 128,466,703 text bytes on this host. These are seed-built first stages. No public selfcheck, new action representation or runtime change is claimed.
