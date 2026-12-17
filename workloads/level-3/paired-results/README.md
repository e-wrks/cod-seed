# Which two trees can enter sameAtom?

[readPair](Pair.inc) returns two live trees. One result binder N lets the caller compare the two trees **from that call**. The next call selects again. On a hit followed by a miss, the first cached tree and the last fresh tree both hold 41. Their equal atoms give no proof that they have one owner.

This is a private comparison from 9fb5484 for [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7823217634). Ordinary forwarding, target lifetime and cancellation follow [v0.4.0, Lexical record results](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/ResultsAndCleanup.md#lexical-record-results). The bounded contracts follow [#81, Which two trees share an owner?](https://github.com/e-wrks/cod-lang/blob/e588a77da81fb2661d32490d0d195c6a421d1d67/design/ParameterUnification.md#which-two-trees-share-an-owner) and [#72, Invocation contracts under composition](https://github.com/e-wrks/cod-lang/blob/7040b37e1d2980fdef06c1729053a685fd92dfc7/spec/libraries/Monad.md#invocation-contracts-under-composition). Those proposals remain experimental.

## Replay

Use the primary Linux x86-64 checkout, pinned SDK and the 1259b0c runtime and provider objects. Reserve one private build slot. From the repository root run

```sh
set -eu
h=workloads/level-3/paired-results
work=$(mktemp -d /ws/EvtWorks/cod-stages/paired-results.XXXXXXXX)
bash "$h/prepare.sh" "$work"
python3 -B "$h/verify.py" "$work"
cat "$h/Pair.inc" "$h/Forward.inc" "$h/Client.inc" > "$work/read"
bash "$h/run.sh" "$work" "$work/read" --run
bash "$h/run.sh" "$work" "$h/Ready.inc" --lower
```

[prepare.sh](prepare.sh) assembles the historical mixed-owner and stored-action sources with the [identity patch](../singleton-choice/identity.patch) used at 165f6e9. It rebuilds one private seed and booter and compares the generated C provider files with the installed originals. The private seed also translates a separate CoD checker. Its [build](checker/build.sh) reuses the earlier scanner driver, later-error check and byte I/O. This is a trusted translation. Asking that booter to check the separate checker stops at Reader storage at 21:11. There is no installation or successor build.

[verify.py](verify.py) checks declarations, C provider generation and hosting. Across these three commands, the ordinary tests give 27 passes and 24 expected stops. The bounded route gives 72 passes and 96 expected stops. A rejection produces no provider. A further 72 calls exercise just the separate checker. The movement tests also link two native objects with the existing observer. The Python fixture runner supplies inputs and checks observations. It makes no admission or execution decisions for [run.sh](run.sh).

## From one result to two

The ordinary private booter runs [Use.inc](Use.inc) with exact X for both inputs and output, including direct [forwarding](Forward.inc). It also delivers a fixed split view with X before and Y after. It rejects passing those split projections to one O, promising only X for an arm returning Y, and returning a second loan into a departing local store.

For bounded inputs [the CoD checker](checker/body.cod) reads a deliberately small declaration slice. It checks both arms and any wrappers before the [client](Client.inc). X and Y are fixed. Each fresh binder gets one identity per reception. Both components of a shared result carry that identity. Two binders get independent identities even when their bounds agree. If both inputs have X by declaration the bound has one possible actual. The two comparisons use only published facts. Neither flag values nor the selected fields of an implementation participate.

After admission the checker emits ordinary CoD. Each flag selects one of two procedures returning a concrete view. They print 10 for a hit and 20 for a miss. A direct forwarding procedure returns that call's result. The client prints the two comparisons, writes through the original aliases and reads the saved views. Four continuations cover the four possible ordered outcomes. Only one executes in a run.

| Inputs | Calls | Comparisons | Saved a | Saved b |
| --- | --- | --- | --- | --- |
| Hit then miss | 10 20 | 1 0 | 41 47 | 53 41 |
| Miss then hit | 20 10 | 0 1 | 53 41 | 41 47 |

The relocation control grants allocation on X and Y only to the driver, grows each region between reception and the writes and observes four moves over those two runs at each of 32 and 64 regional bits. The results agree. The default lexical width stays fixed.

* Crossing the first comparison to b.after fails. Declaring both inputs in X admits the same call. The explicit guard on separate stores returns false even on 41 and 41. The draft guard on a generic view stops at the subsequent sameAtom call, code 5. The closed guard compares the actual owners. On a fixed shared path it calls sameAtom. On a split path [equalIfShared](Support.inc) reads atoms only after a successful owner test.
* [span](Span.inc) returns a.before and b.after under independent binders. [Its guarded client](SpanClient.inc) observes 0 and saved 41,41 or 53,47. Retaining the guard and changing only the flags to two hits or two misses yields 1 and 0 respectively. Repeating N instead rejects at b.after, 14:34 in the concatenated pair and span, even unused. The note at 14:14 identifies the first selection. Replacing b.after with a.after repairs the proof and retains both calls. The results are 1 with 41,47 and 0 with 53,41.
* Publishing the weaker contract on readPair loses even the within-call proof. The unchanged body and the [replacement exchanging the two after fields](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7810904306) have the same client checks. Guarded clients observe different results. A stronger wrapper fails in both cases. The checker recovers to an independent typed return error at column 33 before handing any program to the booter.
* In the ordinary [publication control](Publication.inc) both deliveries run cleanup. Successful reception prints 90 90 1 100, or 90 90 1 82 when returning both components of a. A failing second cleanup gives 90 90 99 41 in either version. The consumer never prints 1 and the previous value survives. This observes publication through normal reception.

## Ready niladic leaves

[Ready.inc](Ready.inc) gives two exact leaves a common shared result in two written bindings. The checker validates each widening against the incoming public contract, then requires matching choices. With one shared promise the other leaf needs one adaptation. With two shared promises or the same exact X twice, no adaptation is needed. Strengthening an independent promise fails. The checker also rejects an unadapted XX and YY pair. It does no automatic collection across the view.

The closed driver binds [two Steps and one Pair](Steps.inc) in g. Each Pair retains two scalar-result actions. The driver prints 9 after construction. The first action prints 1 and only an empty miss enters the second, which prints 2. The scalar selection chooses a fixed view procedure over already live loans. A hit gives 9 1 10 1 41 47. A miss gives 9 1 2 20 0 53 41. For two receptions the driver saves the first view, changes the cache hit flag and invokes the same action again. The second call can choose the other owner. Only an exact common owner admits the cross-call comparison here without a guard.

[model.py](model.py) enumerates 36 ordered choices from XX, XY, YX, YY, shared and independent. Nine guarantee within-call sharing, with zero, one and two adaptations in 3, 4 and 2 cases respectively. Two guarantee cross-call sharing. Equal component bounds alone give 17 false admissions. Keeping only independent bounds loses seven proofs. The tests independently supply explicit common annotations for each choice and check both uses. The checker admits 9 plus 2 and rejects 61. This enumeration makes no native transport claim.

## Measured costs and first limits

Whole-caller Linux x86-64 object text from `size` includes the driver and observations. Input lines for the ordinary controls include the full module. Bounded inputs are the declaration and client slices. The compiled columns include 20 common support lines and, for choices, 21 action support lines.

| Caller | Input lines | Compiled lines | Object text bytes |
| --- | ---: | ---: | ---: |
| Ordinary X, direct | 50 | 50 | 11,709 |
| Ordinary X, forwarding | 55 | 55 | 12,181 |
| Ordinary X, span and another read | 57 | 57 | 12,773 |
| Closed direct | 15 | 86 | 24,877 |
| Closed forwarding | 20 | 92 | 25,813 |
| Closed guarded span | 20 | 94 | 25,677 |
| Ready with two, one or zero adaptations | 7, 6, 5 | 85 | 19,813 |
| Exact common X | 5 | 85 | 19,813 |
| Two saved choice results and guard | 9 | 113 | 31,261 |

For unchanged ready targets the three adaptation counts produce byte-identical lowered source. One choice has one written invocation site. Two have three sites with two executed. The separate checker has 294,817 text bytes. Its code and the duplicated paths are trial costs. These measurements do not forecast general dispatch performance.

The booter stops at the bounded result bracket in readPair (22:8 with Support.inc). [Action.inc](Action.inc) also stops at the bounded annotations. Reducing to one fixed X still stops at the view-valued action formal. The scalar operator in Steps supplies the experimental retry behavior. The comparison assumes the required capability and construction access on the two ready actions. It does not implement general capability selection. The separate checker accepts the fixture names, field order, fixed X,Y, one or two fresh result roles, and the shown clients. It supports one additional independent typed return diagnostic. Its source limit is 16 KiB and 4,096 token slots including end of input.

The [earlier single-loan limit](../singleton-choice/README.md#costs-and-first-missing-evidence) still applies. A hidden reader choosing new targets in an unavailable store cannot return this pair by a scalar arm number. The general path would need both live selections with actual owners, access and lifetime, plus a checked relationship across the two result slots, delivered together after cleanup. Neither a general ABI nor dynamic installation inference is tried here.
