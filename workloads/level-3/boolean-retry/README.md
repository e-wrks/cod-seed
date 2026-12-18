# Which supervisor gets the call?

**[Guarded sequencing after a miss or consumption](advance/README.md).** Use this replay for both choice and bind. It distinguishes the first child of a fresh computation from a continuation that must preserve prior commitment and hints.

**[Follow-up for a pure child after a miss](after-miss/README.md).** The original false receiver ran with the session already set to EmptySuccess. Use the follow-up replay to check both private boundaries after a failed child. The commands below reproduce the original comparison.

**A saved rule keeps team 3 and observes the current duty.** Changing the second call to consult the replacement supervisor changes 16 of 64 traces while preserving every Boolean answer. The same program can use ordinary `either` and parser `(<|>)`. A successful false stops parser choice.

This is private evidence from [ea04010](../shared-bind/README.md) for [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7827963800). Compare [v0.4.0 Monad, operation families](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Monad.md#operation-families) with draft #72 at 7c1c6f2, [the supervisor caller](https://github.com/e-wrks/cod-lang/blob/7c1c6f288c5ad64c26a0ffe906718c46bfb20c0d/design/ActionReceiverConstraints.md#which-supervisor-gets-the-call) and [choice and sequencing](https://github.com/e-wrks/cod-lang/blob/7c1c6f288c5ad64c26a0ffe906718c46bfb20c0d/spec/libraries/Monad.md#choice-and-sequencing-in-the-trial). The installed tools and public libraries stay at 1259b0c.

## Replay

Use the primary Linux x86-64 checkout with its pinned SDK, existing 1259b0c build and provider objects, Python 3.11 or later, and a sibling cod-effects repository containing 1aabc5c. With the private build lane free, run from the checkout root in a fresh directory.

```sh
set -eu
h=workloads/level-3/boolean-retry
w=$(mktemp -d /ws/EvtWorks/cod-stages/boolean-retry.XXXXXXXX)
bash "$h/prepare.sh" "$w"
python3 -B "$h/verify.py" "$w" ../cod-effects
python3 -B "$h/../shared-bind/regression.py" "$w"
python3 -B "$h/bind.py" "$w"
```

[prepare.sh](prepare.sh) reconstructs ea04010 and builds a second booter with [compiler.patch](compiler.patch). Both use the same private seed, default width and matching generated C providers. This checks seed translation of each private booter. There is no successor build or installation. [verify.py](verify.py) checks declarations, provider generation and hosted execution, leaving each source in `clients` or `original` and logs under `results-*`. Rejected inputs must leave the provider directory empty. The two regression commands separately replay the previous choice and trial-side bind expectations. [bind.py](bind.py) uses isolated copies of the earlier helper vocabulary. The supervisor and parser comparisons use only the private bundled monad.

The replay matched 204 commands across the original and private builds, plus ten object measurements. The corrected booter had 23 accepted callers, 20 located rejections and two cases where checking and hosting diverge as described below. The choice regression matched 117 commands and the separate bind comparison matched 162, including two expected presence failures.

## Observations

[inputs.py](inputs.py) extracts the original [shipment sources](https://github.com/e-wrks/cod-effects/tree/1aabc5c2841e4bda44caa509d21312463cf190c0/applications/monad). It appends a driver in the same module as the private `eligibility` procedure. The unchanged [explicit expression](https://github.com/e-wrks/cod-effects/blob/1aabc5c2841e4bda44caa509d21312463cf190c0/applications/monad/demo.cod#L71-L77) calls the same freight and audit procedures. Both execute all 64 ordered pairs of stock, approval and duty policies. [Run.inc](Run.inc) supplies each policy anew to the same prepared action. The independent expected trace is 51 and false when out of stock, 51 52 and true on approval, otherwise 51 52 and the supervisor marker followed by duty.

[Desk.inc](Desk.inc) constructs both rules before installing any policy. Stock is 1 and approval is 0 throughout.

| Call | Printed words |
| --- | --- |
| Saved under duty 0 | 51 52 53 0 |
| Saved inside duty 1 | 51 52 53 1 |
| Fresh inside duty 1 | 51 52 59 1 |
| Saved after restoration | 51 52 53 0 |

The native `Lookup`, `Frozen` and `Eager` variants test the finite predictions. Respectively, on the second call, substituting fresh changes 16 traces and zero results, repeating the first duty changes eight results, and calling all leaves changes 48 traces. `Fresh` also repeats the entire matrix on team 9. Both installed stages and both private builds independently reproduce the [four earlier policies](../action-syntax-and-pcl/clients/Eligibility.tail) and [31 shipment lines](../native-action-bind/shipping/expected). The latter cover mapping, checked failure, a borrow and explicit join. Shipment never enters eligibility.

[Fault.cod](Fault.cod) prints 1 2 before the construction marker 9. The left invocation prints 11 and throws Stop. The handler prints 21, the right stays idle and the destination retains 41. Removing the handler gives 24:13 and an independent 30:26. Inferred receiver storage also works through a renamed selection of `either`.

## One vocabulary

[Common.cod](Common.cod) binds one Answer instance twice. Its only call method returns false without incoming needs. Ordinary retry constructs the bundled `either` record, invokes its short-circuit `||` method and enters TrueTest once at 20. Parser choice uses the same monad module's `Alternative[M]` requirement and the [pcl implementation](../action-syntax-and-pcl/pcl/Alternative.cod) for Parsing. Pick delegates to [ordered choice via combine](../action-syntax-and-pcl/pcl/Boundary.cod). With a session initialized to EmptySuccess the false receiver skips TrueParse at 30. Token 40 then misses x on y without consuming. Token 50 consumes y, leaving ConsumedSuccess at offset 1. The trial uses the scalar outcome boundary. It does not infer rejection from a Boolean or require the shared-bind rejection adapter.

The two construction and use orders give `9 20 1 0 40 50 1` and `9 0 20 1 40 50 1`. Exchanging the parent declarations preserves behavior. [Three.cod](Three.cod) repeats with three dual receivers, visiting 10 20 30 for true and only 10 for parser false. A single Ordinary-only receiver also works on the ordinary path. Changing just the ordinary application to choice fails for missing evidence at 47:21 or 48:21, including with the dual receiver and visible parser implementation. The independent error survives at 65:33. Removing the implementation selection permits the explicit marker bindings alone and rejects both parser demands at 48:21 and 51:22. There is no fallback Boolean overload.

## What changed and what remains open

At ea04010 all eleven missing-supply probes in `inputs.missing` check, emit and run. They include a skipped supervisor, a preapproved account, an entered supervisor and duty installed only during construction. The old dependency walk looked through each argument to the source expression. That lost a selected record method and also bypassed nested action products. The patch links prepared action arguments to the resulting action. It retains the selected incoming set and connects a local method for requirements discovered later. Existing symbol propagation follows those edges at invocation. A loan of the same record without selection of its call method adds no duty requirement. No receiver representation, runtime or library edits were needed for the fix.

* All eleven now reject, as does missing duty through the action formal. `Skipped` reports the unsupplied outer call at 140:1. Cold construction alone passes. A locally supplied invocation reaches the transitive method. In `Later`, a wrong return at 141:33 stops checking before symbol propagation. This case reports only the independent mismatch and an incomplete check. Fixing that return exposes the supply error. The separate checked-exit and missing-implementation cases recover later errors in the same run. Hosting stops at the first error.
* Naming the three prepared loans before passing them prints 1 2 3 once across 128 calls and passes in all modes. Immediate regional initializers as eligibility arguments give the same prefix in hosting and 3 2 1 with reversed labels. Both standalone paths stop at 134:20 with operand code 5, also on the original positional baseline. The direct `either` initializer in Fault passes in all modes.
* The dual presentation uses two nominal declarations. Removing both stops at 43:5 with code 2. This leaves parent-free capabilities open. With both leaves declaring Stop, an inferred reference to the returned receiver works. Spelling `const ref pair:const either[Stop, Stop] in g` stops at 19:5 with code 2. The library's exported type spelling and an explicit client annotation have separate coverage.

## Costs

| Change or support | Source cost |
| --- | --- |
| Select either and call `both(item, either(customer, supervisor))` | shipping lines 2 and 108, +6 bytes |
| Remove historical incoming clauses | 13 other shipping lines, −401 bytes. Across the eight staged files, 21 lines, −593 bytes |
| [#82 introducers](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/Source.md#generic-clause-introducers) | 10 shipping declarations, −30 bytes |
| [Released receiver and worker](https://github.com/e-wrks/cod-seed/blob/1259b0c55853a4838c57dacbc60ad5883f509dd4/booter/library/monad/__modu__.cod#L102-L118) | Five renames, +5 bytes across data, procedure, result, construction and method. Removing incoming parameters and adjusting punctuation costs −84 bytes, the introducer −3. Block size 568 → 486 bytes |
| Existing parser support | 6 lines / 239 bytes for the requirement. Pick and its module use 25 lines / 1,053 bytes, Boundary 18 / 706. The operator keeps left fixity 600 |
| Test support | Desk 27 lines, run formal 6, common caller 64 including its 19-line token context and reader, three leaves 36, checked departure 29 |
| Compiler | 15 inserted and 13 deleted lines in OperandChecking, including routing rejected direct action demands through existing recovery |

The intermediate sources before changing the introducers match [the earlier staged clients](../action-syntax-and-pcl/clients) byte for byte. No application adapter sits between the saved actions and either operation. The eligibility expression creates an either and a both in the caller's owner per rule. Reuse calls the same receivers without rebuilding them.

On this host, GNU `size -A` reported booter .text 129,721,669 → 129,716,901 bytes and .rodata 4,926,904 → 4,926,696 for equal-length base/test paths. Diagnostic paths affect .rodata. Object .text was unchanged for Desk (65,423), Matrix (102,847), Common (574,911) and Fault (7,519). Explicit had 53,739 and Three 563,995. These are whole objects with different support and drivers. They do not estimate per-call latency.
