# Checking composed actions

A desk prepares two eligibility rules. Each asks an item, a customer
and possibly the supervisor selected when the rule was built. A later
replacement of the supervisor field must leave an existing rule on the
old receiver. The duty in force when that rule runs can change.
Returning the right Boolean can conceal a call to the wrong supervisor.

CoD v0.7.1 [action contracts](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#capability-contracts-for-actions) ·
[passability](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#passability-at-an-action-parameter) ·
[owner reception](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#receiving-and-testing-an-owner) ·
[tail transfer](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#explicit-tail-transfer)

## Follow the selected operation

1. Check the producer against the exposed invocation contract. Retain
   its nominal cap, result roles, selected implementation and any
   prerequisites. A selection from a family needs its interpretation
   through a factory, field replacement, call and return. Handle
   [mandatory reductions and fallback](Selection.md) at the demand.
2. Keep the actual receiver and the location of the field that supplied
   it distinct. Preserve that [selection across growth](OwnerRelativeReferences.md).
   The two steps in [a stored action](https://github.com/e-wrks/cod-seed/tree/35157c24d5e5ba128fbcb71c4fdc809e015c84bd/workloads/level-3/stored-action) can advance by 1 and 7
   even when they came from the same field.
3. Analyze immediate construction separately from the eventual invocation.
   At each call follow the actual operations the receiver can select.
   Subtract definitely installed symbols before propagating outstanding
   [family requirements](CallEntry.md#dynamic-requirements). A receiver
   shared between two positions can be invoked twice with different
   installations. Do not share the computed answers.
4. Pass a result to the next operation only after successful delivery.
   Carry the received owner and projection through cleanup. A loan of
   a field's target can survive a point where a loan of the temporary
   record slot itself has expired. See the [slot case](https://github.com/e-wrks/cod-seed/blob/d62c26390523230d66e8c246ed2386b2e9f079d3/workloads/level-3/view-bind/cases.py#L123-L127).

Trace [booter action requirements](../booter/cod/semantics/ActionRequirements.cod),
[generic interfaces](../booter/cod/semantics/GenericInterfaces.cod)
and [stored selections](../booter/cod/graph/StableActionSelections.cod).
The [seed](../seed/lang_seed_bodies.hh) translates trusted inputs.
The historical comparisons below often use private compiler or library
variants and earlier spellings. Each link identifies the tested source.
They distinguish implementation choices without claiming current support.

## When answers coincide

* In the [supervisor comparison](https://github.com/e-wrks/cod-seed/tree/15c7a1d9aa56c7bc814dffb3226cdfa423915c3d/workloads/level-3/boolean-retry#observations), a factory and the explicit
  calls exercised 64 ordered policy pairs. Following the replacement
  supervisor changed 16 second-call traces with every answer unchanged.
  Retaining the first duty changed eight answers. Following the selected
  methods of prepared actions exposed [eleven missing supplies](https://github.com/e-wrks/cod-seed/tree/15c7a1d9aa56c7bc814dffb3226cdfa423915c3d/workloads/level-3/boolean-retry#what-changed-and-what-remains-open).
  Constructing an idle rule still required no duty.
* In [dispatch](https://github.com/e-wrks/cod-seed/tree/67d54f2/workloads/level-3/action-invocation-and-dispatch#which-implementation-runs) both choices had locator 48 and invocation
  tag 1. Both invoked to 17. Composing them with a second value gave
  17 and 43, then 43 and 17 in reverse order. Keep the public promise
  that selected the operation at preparation. The [durable example](https://github.com/e-wrks/cod-seed/blob/67d54f2/workloads/level-3/action-invocation-and-dispatch/dispatch/Durable.cod#L16)
  and this trial do not establish general support for every cap.
* The [two-layer order](https://github.com/e-wrks/cod-seed/tree/7b7f1921693f42d11591927972e1b21864cfa0e2/workloads/level-3/nested-caps) needs a tier even when the outer
  selection is discarded. Its result needs units at invocation. The
  [live order](https://github.com/e-wrks/cod-seed/tree/46d2c6f941d965f9771a3e8006844e338129f360/workloads/level-3/joined-cap) gave 230, 238, 150, 225 and 357. Distinguish
  reading the price of the saved receiver from making a new selection.
  Compare [reentry](https://github.com/e-wrks/cod-seed/tree/c1e6ed7fc4eeea19fb7e708268f7e448a9dc2a99/workloads/level-3/cap-reentry) and [equal ceilings](https://github.com/e-wrks/cod-seed/tree/7ab1efc22be8e726275d6669b0883768ada5957e/workloads/level-3/cap-forwarding).
* The [Dual trial](https://github.com/e-wrks/cod-seed/blob/6407c8df/workloads/level-3/action-capabilities/native/Dual.cod.in) changed visits from 10 and 20 to just 10
  when two declarations exchanged roles. Gather all contributions to
  the receiving view before dispatch. Check [the local case](https://github.com/e-wrks/cod-seed/blob/e7ba8814/workloads/level-3/action-contracts/native/Local.cod)
  separately from [explicit adaptation](https://github.com/e-wrks/cod-seed/blob/6407c8df/workloads/level-3/action-capabilities/native/Adapt.cod).

## Where owner evidence comes from

| Comparison | What the implementation has to distinguish |
| --- | --- |
| [Imported choice](https://github.com/e-wrks/cod-seed/tree/75424c6/workloads/level-3/action-syntax-and-pcl) and [later reader](https://github.com/e-wrks/cod-seed/tree/67d54f2/workloads/level-3/action-invocation-and-dispatch#which-owner-supplies-a-result) | A branded node index fits a scalar path. Returning a whole three-field record failed there. Delivering independent fields and a six-word view in separate calls exercises other paths. |
| [Forwarding](https://github.com/e-wrks/cod-seed/tree/67d54f2/workloads/level-3/action-invocation-and-dispatch#how-much-can-a-relay-promise) and [fresh scratch](https://github.com/e-wrks/cod-seed/blob/7bc0ded/workloads/level-3/scoped-unification/After.cod) | A special case for an identity body leaves general forwarding open. Source and tree can both survive closure of scratch. Even equal types can demand different result dependencies. |
| [Bind lifetime](https://github.com/e-wrks/cod-seed/tree/4dfe42f3d70225160f6d086b4959591f22ea0499/workloads/level-3/bind-lifetime#ordinary-calls-and-lifetime) and [failure traces](https://github.com/e-wrks/cod-seed/tree/4dfe42f3d70225160f6d086b4959591f22ea0499/workloads/level-3/bind-lifetime#failures-and-live-selections) | Both ordinary calls gave 12. Transferring the borrowed item failed, transferring its parts gave 13. A returned tree loan read 3 then 4. Wrapper cleanup can cancel entry even though an ordinary continuation already ran. |
| [Concrete receiver](https://github.com/e-wrks/cod-seed/blob/4dfe42f3d70225160f6d086b4959591f22ea0499/workloads/level-3/bind-lifetime/Receiver.inc) and [scalar adapter](https://github.com/e-wrks/cod-seed/blob/4dfe42f3d70225160f6d086b4959591f22ea0499/workloads/level-3/bind-lifetime/Scalar.inc) | Looking up the tree in the installed context can hide a lost loan. Choose a second tree in the same owner with the same end offset. The selection can still distinguish 112 from 12. |
| [Mixed owners](https://github.com/e-wrks/cod-seed/tree/5810ea34495626eadd4460033afa156d87d520c3/workloads/level-3/bind-passability) and [paired reception](https://github.com/e-wrks/cod-seed/tree/e3ed96631dfcc259c344d1e1109dd03b1a13f6e5/workloads/level-3/paired-results#from-one-result-to-two) | A private encoding can run a call before checking the written existential parameters is supported. Independent binders can discard a sharing proof. After movement the saved pairs read 41,47 and 53,41. [Failed publication](https://github.com/e-wrks/cod-seed/blob/e3ed96631dfcc259c344d1e1109dd03b1a13f6e5/workloads/level-3/paired-results/Publication.inc) supplies no pair. |

For the [fixed-target adaptation](https://github.com/e-wrks/cod-seed/tree/e3ed96631dfcc259c344d1e1109dd03b1a13f6e5/workloads/level-3/paired-results#ready-niladic-leaves), zero, one and two written
adaptations produced the same lowered code with 19,813 bytes of
[object text](https://github.com/e-wrks/cod-seed/tree/e3ed96631dfcc259c344d1e1109dd03b1a13f6e5/workloads/level-3/paired-results#measured-costs-and-first-limits). A scalar branch only chose already available
targets. A hidden reader delivering a new target needs fresh owner
evidence at reception. Keep the explicit result where it establishes
the fact cheaply. Revisit inference when an actual caller loses the
guarantee or has to repeat that proof.

### Choosing a discriminating caller

These comparisons use the implementation at each linked revision.
Keep its private spelling and scope with the observations.

| Possible false conclusion | More revealing comparison |
| --- | --- |
| A one-word choice can deliver a record | Compare the [branded index](https://github.com/e-wrks/cod-seed/blob/75424c6/workloads/level-3/action-syntax-and-pcl/cases/Tree.cod), the [imported choice](https://github.com/e-wrks/cod-seed/blob/75424c6/workloads/level-3/action-syntax-and-pcl/pcl/Alternative.cod) and the [three-field result](https://github.com/e-wrks/cod-seed/blob/75424c6/workloads/level-3/action-syntax-and-pcl/limits/Wide.cod) that stopped at the receiver result. |
| Matching scalar answers establish the tree loan | The [scalar control](https://github.com/e-wrks/cod-seed/tree/ea04010609c25506a8b3513188453942e012c473/workloads/level-3/shared-bind#evidence-lifetime-and-limits) can lose the tree identity. In the [later local action](https://github.com/e-wrks/cod-seed/blob/7bc0ded/workloads/level-3/scoped-unification/Third.cod), close the scratch owner and inspect the retained results. |
| Sharing the receiver permits one invocation | Repeat the [generic charge](https://github.com/e-wrks/cod-seed/tree/216b763f7d1e09f498b4ed12d70fa360f3c123e9/workloads/level-3/cap-invocation) with the same selection in both slots. Count both visits. |
| A successful shipment run exercised eligibility | Call the [factory](https://github.com/e-wrks/cod-seed/blob/ea04010609c25506a8b3513188453942e012c473/workloads/level-3/action-syntax-and-pcl/clients/shipping.cod#L105-L110) directly. Compare [fresh rules](https://github.com/e-wrks/cod-seed/blob/ea04010609c25506a8b3513188453942e012c473/workloads/level-3/action-syntax-and-pcl/clients/Eligibility.tail) with the [two retained selections](https://github.com/e-wrks/cod-seed/blob/15c7a1d9aa56c7bc814dffb3226cdfa423915c3d/workloads/level-3/boolean-retry/Common.cod#L8-L20) used above. |
| A local supply survives a transfer | Remove the outer supply in the [callback case](https://github.com/e-wrks/cod-seed/tree/430e2c75cbe85a6b9fc163c73eb3d5fc0de81d5e/workloads/level-3/fallback-entry#supply-at-the-callback-entry) and compare ordinary invocation with a transfer that retires the supplier. |
| A Boolean result establishes parser success | The [scalar control](https://github.com/e-wrks/cod-seed/blob/cc0b75692084bdeae59f0f1b138e40faa5c742b5/workloads/level-3/choice-exits/Flag.inc#L1-L9) can return false on either outcome. Follow the [retry helper](https://github.com/e-wrks/cod-seed/tree/ea04010609c25506a8b3513188453942e012c473/workloads/level-3/shared-bind) through both failed arms before accepting delivery. |

## Call boundaries in parser libraries

[Ordinary retry](https://github.com/e-wrks/cod-seed/blob/cc0b75692084bdeae59f0f1b138e40faa5c742b5/workloads/level-3/choice-exits/Pending.inc#L39-L53) can merge the hint for x at offset zero
after the right reader returns an empty success. A transfer retires
the wrapper first. Only bare `if returning` sees a pending transfer.
Even with the same scalar zero, the later error can lose x.
[Cleanup failure](https://github.com/e-wrks/cod-seed/tree/cc0b75692084bdeae59f0f1b138e40faa5c742b5/workloads/level-3/choice-exits#pending-return) leaves 41 in either destination but can
cancel the transferred call before it consumes input. A
[limited supply proof](https://github.com/e-wrks/cod-seed/tree/430e2c75cbe85a6b9fc163c73eb3d5fc0de81d5e/workloads/level-3/fallback-entry#the-bounded-proof) covered direct ordinary calls of one
local first `here` formal. A separate argument read, uncovered branch,
transfer or delayed invocation needs its own proof.

In the [two-entry comparison](https://github.com/e-wrks/cod-seed/tree/7944c95e36458366d87329c3fd28a293fd51332b/workloads/level-3/boolean-retry/advance#two-points-of-entry) start a fresh bind on `r`
after a miss on x. Separately, consume `ar` and retain the hint x for a
later failure expecting y. The helper must first inspect the previous
outcome and save consumption and hints. Initialize empty success for
each new child only after saving what its parent needs. Compare the
[entry to advance](https://github.com/e-wrks/cod-seed/blob/579ebbdb93eb4bb13dccd51eb993d763e2814bfa/workloads/level-3/shared-bind/Boundary.inc#L17-L21) with the [explicit success write](https://github.com/e-wrks/cod-seed/blob/579ebbdb93eb4bb13dccd51eb993d763e2814bfa/workloads/level-3/shared-bind/Reader.cod#L42-L47)
in the library reader. Removing the latter exposes the pure case.

| Entry initialized | Fresh bind | Expected tokens on `ar` |
| --- | --- | --- |
| First step only | Reads r | y |
| Continuation only | Skips the reader | x, y |
| Both | Reads r | x, y |

The [earlier fix](https://github.com/e-wrks/cod-seed/tree/579ebbdb93eb4bb13dccd51eb993d763e2814bfa/workloads/level-3/boolean-retry/after-miss#why-the-boundary-matters) and [sequencing code](https://github.com/e-wrks/cod-seed/blob/7944c95e36458366d87329c3fd28a293fd51332b/booter/library/pcl/Choice.cod#L75-L131) separate
a pure false value from a miss. On [checked departure](https://github.com/e-wrks/cod-seed/tree/7944c95e36458366d87329c3fd28a293fd51332b/workloads/level-3/boolean-retry/advance#exception-observations)
both variants preserved 88 and ran cleanup. The residual session field
differed on two throws. Revisit its meaning if a recovery caller depends
on that field. A result alone cannot settle this.

[Stored expression rules](../workloads/level-3/stored-expression-rule/)
gave 101, 105, 202, 400, 300 and 41 across both regional widths.
They exercise separate grammar and result owners. For cuts, a counter
kept only on the active parser context missed a direct ordered choice.
The [session implementation](https://github.com/e-wrks/cod-seed/blob/24b4b4136b7a91254bf387b915644ece6f5d7a41/workloads/level-3/parser-authoring/pcl/Boundary.cod) uses a place alias so both paths
see the same count. An [isolated monad client](https://github.com/e-wrks/cod-seed/blob/34726dbf8e810cca4fa4061b77fb146054331e06/workloads/level-3/parser-authoring/Regular.cod#L63-L75) and a
[private reader](https://github.com/e-wrks/cod-seed/tree/e8b6ea5e9aed3bbfbc7e7255019373c09736593d/workloads/level-3/parser-authoring#qualified-locals) with a marker and wider mapper do not
establish that the bundled library accepts the same composition.
