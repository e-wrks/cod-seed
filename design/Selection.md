# Matching declarations and choosing a method

[Chain](../workloads/level-2/borrowed-result-owners/Chain.cod) calls `score`.
One method requires a shared owner and returns 1. Another allows independent
owners and returns 2. Inside `X is Z && Z is Y` the two inputs share an
owner, even when they point to different trees. The client prints `1 3 1`,
with 3 from the branch that skips the call.

[CoD v0.7.1 declaration and call clauses](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#declaration-and-call-clauses) ·
[Owner equalities](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#specificity-of-input-owner-equalities) ·
[Knowhow relations](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#knowhow-relations) ·
[Producer bounds](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#collecting-producer-bounds)

## Keep the questions separate

* **Does an implementation fulfill a promise?** Open the required binders
  as fresh rigid parameters. Solve the implementation's flexible roles by
  their uses under the matching scopes. For a parcel in L and a limit in R,
  an implementation declaring T then S but using S then T needs S = L and
  T = R. Positional renaming misses that correspondence. Requiring one owner
  for both would reject a pair the promise allows. Preserve public labels
  from the invoked contract. See [Both](../workloads/level-3/scoped-unification/Both.cod)
  and the [worked correspondence](https://github.com/e-wrks/cod-lang/blob/98eb71d6051c69c68f7037bd344d4540ea48d3a3/design/ParameterUnification.md#what-may-the-checker-solve).
* **Is a candidate applicable here?** Project written operands onto that
  declaration's parameters. Apply explicit arguments and solve eligible
  binders from the inputs. Account for placement, kind, access, constraints,
  [open numerals](ScalarValues.md) and established branch facts. A call may
  supply one owner for two independent roles. A repeated role needs proof
  that the actual owners agree. Keep unavailable evidence pending or
  diagnose the missing proof at its consumer.
* **Which applicable requirement is stronger?** Align declared roles and
  compare requirements under mandatory consequences. Strict implication
  gives a stronger requirement. Equivalence adds no distinction. Preserve
  ambiguity among incomparable best candidates. Counts of clauses, proof
  paths, source order, expected results and private bodies supply no rank.
  Apply the specified fewer-defaults preference only after ordinary
  specificity, where the matches otherwise tie.
* **How is a knowhow demand fulfilled?** Follow mandatory reductions,
  then resolve ordinary implementations in the selected world. Use
  `defaults via` only as the specified fallback. An ambiguity or a pending
  proof cannot be repaired by switching to a fallback. Preserve the
  identity of an operation shared by `using` through this process.

## Where owner evidence applies

Carry facts on reached edges. Retain what holds on every incoming path
at a join. For `(X is Z || X is Y) && Z is Y`, the final equality makes
both alternatives imply `X is Y`. The disjunction alone cannot justify that
conclusion. Splitting the second test into a nested branch must preserve
the result without changing calls before the second test. The obligation
does not prescribe a general theorem prover.

For a set parameter, collect the least union of the published bounds at
its designated producer inputs after mapping the operands. Do not shrink
a reader's promise to the owner observed in one implementation. Opening a
[bounded result](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#bounded-existential-owners)
introduces the actual owner for this delivery. Its bound proves membership.
[Binder position](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#opening-an-owner-on-a-returned-reader)
matters. A reader returned with an outer owner binder fixes that owner
once for the selection. A binder inside the invocation result can select
a different owner on each success. Carry the evidence needed for
[owner resolution](OwnerRelativeReferences.md).

## Checking the clause at the right call

The [scoped relay](https://github.com/e-wrks/cod-seed/tree/7bc0dededd1d16708b58d69c5a3d9b540f622690/workloads/level-3/scoped-unification#public-correspondence) and [outer call](https://github.com/e-wrks/cod-seed/tree/31922d9/workloads/level-3/explicit-call-admission#two-operands-and-four-public-slots) comparisons
varied one clause at a time. They used private implementations. At
`compare_pair` the public order is A, B, U, V. The requirement
`Relative[A,B]` consumes no extra argument. The inner `relation` has
two owner roles L and R of its own. Two loan positions cannot reconstruct
all four outer slots.

| Change | Observation in the trials |
| --- | --- |
| Infer arguments, supply all four in order or name V then U | 41, 42 and 43 through either implementation |
| Put owners in the two initial type positions | Unsupported type argument. A precise kind diagnostic was unverified. |
| Use L and R on the outer call | Code 9 |
| Replace Limit with Parcel, keeping both owners | Code 2 |
| Exchange only the two actual owners | Code 5 |
| Move just U to the front | Its positional argument moved too. Named clauses and the inner call were unchanged. |

The [direct operation](https://github.com/e-wrks/cod-seed/blob/31922d9/workloads/level-2/knowhow/Direct.cod#L14) accepted inference but stopped on
explicit positional owners. A separate [parameter label control](https://github.com/e-wrks/cod-seed/blob/31922d9/workloads/level-2/argument-defaults/Conflict.cod)
on [1259b0c](https://github.com/e-wrks/cod-seed/commit/1259b0c55853a4838c57dacbc60ad5883f509dd4) left the positional call ambiguous while both
labeled orders gave 2 after exchanging names on one method. A body
returning `100 * a + b` distinguished 708 from a reversed mapping.

[Pipeline](https://github.com/e-wrks/cod-seed/blob/7bc0ded/workloads/level-3/scoped-unification/Pipeline.cod) gave 43 in both declaration orders. A writable
target justified an allocation-capable formal in the public contract.
A nonallocating implementation did not remove that requirement from the
caller. The [comparison](https://github.com/e-wrks/cod-seed/tree/7bc0ded/workloads/level-3/scoped-unification#scope-and-cost) tracked at most three owner pairs.
This leaves general representations open. Compare the
[composed action callers](ComposedActions.md#where-owner-evidence-comes-from).

### Explicit policy slots

[Parcel policy](../workloads/level-2/parcel-policy/Policy.cod) passes 12 and
3 twice. Only the policy in the call clause changes.
[CoD v0.7.3 Calls](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Calls.md#declaration-and-call-clauses)
gives `forall [P, Score[P]]` one type slot. The cap form has one cap
slot. The two UInt64 formals supply no evidence for either choice.
`forall [Score[Weight]]` requires evidence and has no open slot.

Map written arguments once against each candidate's public header. Keep
the position among type and cap parameters separate from the position
among all slots, which include owners. Retain the defining identity in
the substitution through inference and in the specialization key.
A standalone call needs the same checks even in a file with no locals.

Use the resolved head and operation in the body recipe. Compare the
completed requirement terms with selected implementation blocks before
checking the body call. A fixed policy and a substituted policy naming
the same declaration demand the same evidence. A cap on the head can
select an ordinary scalar method. An action signature still needs the
corresponding action proof.

During checking the module's private reservation can hold its own
defining heads, operations and ordinary two-input contributions.
Use these entries only for the current interpretation's evidence.
Public lookup skips the reservation. Retain the selected implementation
in the request and specialization key so equal data operands can reach
different definitions.

### Isolating a change in applicability

Start with the [direct client](https://github.com/e-wrks/cod-seed/blob/67d54f2/workloads/level-2/knowhow/Direct.cod), then vary the [inner clause](https://github.com/e-wrks/cod-seed/blob/7bc0ded/workloads/level-3/scoped-unification/check.py#L199-L218)
with the [outer client](https://github.com/e-wrks/cod-seed/blob/7bc0ded/workloads/level-3/scoped-unification/Both.cod#L20-L32) unchanged. The [reverse comparison](https://github.com/e-wrks/cod-seed/blob/31922d9/workloads/level-3/explicit-call-admission/check.py#L177-L208)
fixes the relay and varies its caller. Reconstructing roles from
[loan positions alone](https://github.com/e-wrks/cod-seed/blob/7bc0ded/workloads/level-3/scoped-unification/compiler.patch#L784-L831) in the historical implementation
misses the two leading type slots.

Keep the [overload controls](https://github.com/e-wrks/cod-seed/tree/71c9984805accb138cdafe77d62ef64420e05ae1/workloads/level-3/overload-selection) and [literal cases](https://github.com/e-wrks/cod-seed/tree/d5a1747b2493da3bdfdef0ba61385e4de3d8e3a6/workloads/level-3/overload-literals)
separate. In a UInt8 and UInt64 family, 1 leaves a tie and 256 selects
UInt64. In the [two-tier comparison](https://github.com/e-wrks/cod-seed/tree/7bc0ded/workloads/level-3/scoped-unification#which-method-runs), naming both roles
excluded the shared method and changed 60 to 1743. In the
[procedure variant](https://github.com/e-wrks/cod-seed/blob/31922d9/workloads/level-3/explicit-call-admission/check.py#L128-L149) a Boolean method alone read `@rate`,
yet a numeric call still needed the supply. Installing 59 gave 1731.
Moving the read to the selected method gave 1759. The first observation
concerns the whole family and the second concerns the selected body.

## Implementation and limits

The [seed](../seed/lang_seed_bodies.hh) needs the choices that affect
translation. The booter checks [operands](../booter/cod/semantics/OperandChecking.cod),
[generic interfaces](../booter/cod/semantics/GenericInterfaces.cod) and
[knowhow relations](../booter/cod/semantics/KnowhowRelations.cod).
Compare [call clauses](../workloads/level-2/call-clauses/),
[shared comparisons](../workloads/level-2/declaration-identities/) and
[borrowed results](../workloads/level-2/borrowed-result-owners/).

[Propagation within a guard](https://github.com/e-wrks/cod-seed/commit/52770b950b1e9233452b198813c7f016b14d638b) covers one join. At
[3860d6e](https://github.com/e-wrks/cod-seed/blob/3860d6eab9ebbe3239fb8dfa6030a4f3e19103da/booter/cod/semantics/OperandChecking.cod#L4460-L4518),
nesting `if (Z is Y)` inside `if (X is Z || X is Y)` still gave `2 3 2`
in both booters. The combined guard gave `1 3 1`. The disjunction alone
correctly gave `2 2 2`. A call before the second test cannot rely on it.

Prefer a checked producer promise when a client needs a stronger guarantee.
[Defer stronger analysis](https://github.com/e-wrks/cod-lang/blob/98eb71d6051c69c68f7037bd344d4540ea48d3a3/design/README.md#when-to-defer-stronger-analysis)
when one explicit step preserves the caller's promised inference,
diagnostics and outcomes at little cost. Reconsider it when a caller
cannot express the operation or recurring branches impose substantial cost.
