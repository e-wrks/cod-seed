# Native bind and independent argument contracts

All five [implementation inputs](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7851271137) go directly to the seed-built private CoD compiler. The driver checks declarations, emits C providers, hosts the program and emits a linkable object. No client rewrite, externally generated specialization or separate admission checker participates. [Verification scope](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7852272980).

## Replay

Use the primary checkout and the [private profile prerequisites](../private-profile/README.md#build-and-verify). Run serially from the repository root. The last command checks the five files against 2396a80, runs the inputs and their independent controls, and verifies the installation hashes again. Its throwaway library and observations live only in the supplied build directory.

```bash
set -euo pipefail
d=workloads/level-3/private-profile
trial=$(mktemp -d /ws/EvtWorks/cod-stages/native-bind.XXXXXXXX)
bash "$d/prepare.sh" "$trial"
bash "$d/build.sh" "$trial"
bash "$d/check.sh" "$trial"
bash workloads/level-3/native-bind/verify.sh "$trial"
```

The clean replay matched 259 declaration, provider and hosted checks plus 31 separately linked executions. The 11 cases with a C visit observer use the linked run in place of hosting. The earlier profile contributes 25 additional checks, including the separate guarded parser. All 50 installation hashes matched.

## What runs

| Unedited input | Hosted and linked stdout | Object .text bytes | Regional requests / bytes |
| --- | --- | ---: | ---: |
| [Concrete](../bind-passability/Concrete.cod) | 1150 750 | 11923 | 7 / 101 |
| [Twice](../bind-passability/Twice.cod) | 1150 750 | 11923 | 7 / 101 |
| [Decide](../two-formals/Decide.cod) | 50 50 49 1 then 50 49 49 0 | 10523 | 10 / 60 |
| [WidthBind](../bind-widening/WidthBind.cod) | 42 141 400 | 10595 | 7 / 107 |
| [PickBind](../bind-loan/PickBind.cod) | 50 49 49 then 50 50 49 | 11503 | 14 / 180 |

The numbers cover whole clients on this host. [The reserve observer](../action-invocation-and-dispatch/reserve.c) counts requested region bytes. It excludes stack slots and compiler memory. The uninstrumented ordinary score control takes 7747 text bytes and 3 requests for 48 bytes. The ordinary decision takes 8191 and 6 for 56. Both use the declaration introducer edit. The concrete action decision takes 10123 and the same 10 for 60 as the generic decision.

[Linked visit markers](../bind-passability/visit.c) record 1 immediately after construction. No child has entered. Each report then visits 10, 11, 20, 30 for the producer, its cleanup, scoring and scaling. The first receipt keeps 1 and the spare target even as cleanup redirects the reader, changes its saved word to 7 and writes 5 through the original selection. The 100-point spare marker distinguishes that target from an equal-valued tree. The second receipt sees the other tree. Saving a receipt across the next call, moving the owner and writing 9 gives 750 then 1190. The [movement observer](../fixity-expressions/observe_move.c) checks the actual moves under 32- and 64-bit regional offsets.

In the failure variant only 1, 10, 11 appear. The handler prints 91 and the pending destination stays 41. Independent throws at each stage require a handler and reach it when supplied. A receiver reading an uncovered symbol fails presentation under Ordinary even with an ambient supply. A locally discharged price adds 20 to each scaled answer.

## Contract and implementation

[Source, View and argument contract binders](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Source.md#view-and-argument-contract-binders), [Calls, Passability at an action parameter](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#passability-at-an-action-parameter) and [libraries/Monad](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/libraries/Monad.md#proposed-capabilities-for-composition) are v0.5.0 proposals used for implementation.

* The [requirement](../private-profile/ordinary/Core.cod), [implementation and field](../private-profile/ordinary/Provider.cod) each state the directional relation. The unary head declares a cap. The methods use their own view and exception binders. The private carrier still has four type arguments and one owner. Its field uses the same qualified input notation as a parameter. The [module root](../private-profile/ordinary/__modu__.cod) still re-exports the operator and implementation. No extra receiver parent or adapter is needed.
* The booter checks the two occurrences of the private argument name in the qualification and signature. It publishes a distinct `PassageFormal` slot and the resolved producer term. The witness adds no explicit argument. The spelling without ∃ also works. The earlier `val const A` spelling no longer supplies this proof. The verifier changes the requirement, provider and field individually, including a switch back to the old field marker. Each breaks the program.
* Each application matches the producer before checking the actual continuation. The selected operation supplies two distinct instantiations. The previous result must be the producer referenced by the next qualification even when all the actual types happen to be UInt64. The existing private member key records the proved preparation convention alongside the type. The checked field initializer must preserve that convention. Body checking and lowering use it to borrow the Hit receipt, read a word after cleanup, widen a byte or lend the original location. Reversing scalar and view uses in one client and moving the unchanged helper into a renamed import exercise substitution and publication separately.
* `decide` calls no Monad operation. It has one compiled body. Its receipt is opaque to ordinary arithmetic and cannot substitute for the UInt64 result. The checker fixes the producer access and checks both complete unary inputs against the same receipt role and owner before invocation. A writable demand on a readonly loan fails in either position even if the branch would be skipped. Two value reads are admissible. The live bit is read after cleanup. The swapped pair visits 20 then 30 across the two fixtures, compared with 30 then 20 originally. A copied bit or another live bit also selects the earlier branch. Separate calls can use different pairs in one program.
* The original checked receiver tag and locator still occupy two words. Each of the two quantified continuation arguments to the direct helper adds one temporary word in its call frame for the proved preparation mode. At the selected use one branch reads bits or passes the locator and owner view. The mode cannot select the continuation or change the user's branch. No extra regional allocation, persistent format, runtime helper or public ABI change is involved.

## Measured compiler costs

Compared with a separate cb0f062 assembly, the private booter sources change by 406 insertions and 70 deletions across 14 files. The patch file also contains regenerated hunk positions. The two library files change six lines. The client edit count is zero. The checked operand record gains one UInt64 role index. Parameter metadata retains cap and view kinds. The private compiler executable's GNU `size -A` .text section went from 131,823,669 to 132,199,045 bytes on this host (+375,376). This excludes path-dependent diagnostic strings. The fresh private build took 2m46s. Use the same SDK and build flags for comparisons.

## Limits and earlier evidence

This is a bounded private path. It covers unary action parameters and one producer name, the checked empty Ordinary cap, the existing concrete Hit layout and word conventions, and direct decision bodies over present UInt64 loans in one owner. The direct path requires selected local receivers and no checked exceptions on those formals. General effect polymorphism, arbitrary result layouts, packs and general transport remain outside this evidence. The provider's private type argument encoding remains. Redundantly grouping all three action arguments as `twice((x),(k),(h))` still stops at 43:27 with code 2. This is a coverage limit. No standalone execution by the trusted seed or public self-hosting change is claimed.

The declaration and provider commands preserve later independent errors on the tested bad calls. Hosting may stop at the first error. Syntax errors, unsupported signatures and some invalid bodies still stop earlier. Removing the only Monad requirement stops at publication for checking and providers, and at the use when hosting. No failed provider may leave output. [Report](../report-pair/Report.cod) independently verifies fresh owner correspondence. Exchanging only its declared source and tree result owners fails at 18:14.

The [previous compiler](https://github.com/e-wrks/cod-seed/tree/cb0f062398722d1f270f1427f639f56625c11825/workloads/level-3/private-profile) stopped at Concrete 29:16, Twice 27:5 and Decide 23:5. It already ran WidthBind and PickBind with the private marker. The [adapted mixed example](https://github.com/e-wrks/cod-seed/tree/5810ea34495626eadd4460033afa156d87d520c3/workloads/level-3/bind-passability) and [external specialization](https://github.com/e-wrks/cod-seed/tree/3ed5d523762b626efa3eda81c9f16039b17883e0/workloads/level-3/two-formals) remain historical controls.
