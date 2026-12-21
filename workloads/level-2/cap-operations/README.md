# Selecting an action with a cap

Run the focused checks against a matching regular build.

```sh
python3 -B workloads/level-2/cap-operations/check.py build
python3 -B workloads/level-2/cap-operations/check.py build build/checked/bin/cod-booter
```

The [adopted contracts for Monad and Alternative](https://github.com/e-wrks/cod-lang/blob/656d451e169c9b67ac62444f9454a0b09e6dd34c/spec/libraries/Monad.md#capabilities-for-composition)
give the operations method-local result and exit parameters. The continuation in
[Operations.cod](../../../booter/library/monad/Operations.cod) binds its own
[private argument witness](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#passability-at-an-action-parameter).
The declaration cases cover scoping and the two alternative spellings. The
hosted marker 77 in the harness runs only after a successful check.

[Select.cod](Select.cod) supplies a deliberately simple provider. It returns
one input cold. [Pair.cod](Pair.cod) uses the selected declaration in direct
call syntax. The first implementation gives 41 then 61 after editing the
targets. Returning the other formal gives 43 then 63. The public labels
stay x and y even when the provider renames its formals.

[Inheritance through caps](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#inheriting-knowhow-implementations-through-caps)
keeps the actual cap on the selection. A silent receiver under a child cap
that adds a draft needs that supply on invocation. The controls exercise
an exact implementation, a nearer ancestor, a shared ancestor through a
diamond, and a conflict between incomparable providers in either order.

This comparison exercises two already placed niladic inputs with scalar
results and no checked exits. The infix and parser checks below exercise the regular implementations.

An imported fee can arrive as a short name, an alias, a qualified
inclusion or an inherited member. All name the same required symbol.
The two visible names remain usable even when only one installation is
present. Supplying a different module's fee still fails.

For a conflicting demand the checker keeps the competing declarations
and reports their contributing `extends` edges. In the six orders of
Policy, Near and Side, Near dominates Policy. The surviving origins
are Near and Side. Demand extends Join once. Removing the implementation
on Near makes its edge to Policy relevant again.

## Checking the provider before a call

[Ordinary.cod](Ordinary.cod) is a local test provider for the
[passability requirement](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#passability-at-an-action-parameter).
The producer delivers A. Each continuation supplies its formal P. The
receiver uses a private pack K to hold that formal. The checker follows
the sole factory return through the constructor, both field writes and
the nested call. It checks the result and the two checked exit roles
before any client can make A and B coincide.

This declaration check covers the local product, constructor and method
in that order, before the implementation. Renaming private roles,
exchanging independent writes and reordering or repeating exits work.
Changing a field, the source of the passability requirement, the handoff
or the result fails even when idle. An extra operation in any of the
three bodies is outside this specialization and must be diagnosed.
## Applying the selected operation

The same script reads the original [WidthBind](../../level-3/bind-widening/WidthBind.cod)
and [PickBind](../../level-3/bind-loan/PickBind.cod) clients. It changes
the import to this directory’s provider and writes direct calls such as
`(>>=)(read, change)` for the infix expressions. No receiver edits or
conversion helpers are needed. The direct calls exercise the separate provider fixture so the tests can vary a field, header or body in isolation.

For this single constructor return the compiler specializes the two field
writes and the nested call. Each continuation supplies its own complete
formal. Construction checks the handoff even if no invocation follows.
Both written orders are checked, including `(>>=)(change -> k, read -> x)`.
The failure cases retain the continuation's location and the independent
bad return within the diagnostic budget. Status 8 identifies incomplete
checks. Rejected runs do not emit a provider or execute the final marker.

| Caller | Observation |
| --- | --- |
| WidthBind | 42, 141 and 400. Editing the byte and using a batch above 32 bits gives 256, 355 and 4294967397. |
| PickBind with Add | 50, 49 and 49. The value read follows producer cleanup. |
| PickBind with Increment | 50, 50 and 49. The writable input keeps the original target across redirection. |
| Replacement return in cleanup | 50, 49 and 50 for Increment. The replacement selects the other target. |
| Failed cleanup | 91, 41, 49 and 49 for each plan. The handler observes the old pending value and no continuation enters. |

Four separate linked observations on Linux use the existing native visit,
reservation and movement observers. Markers 1 and 2 surround both plan
constructions, 10 and 11 record producer entry and cleanup, and 20 or 30
records the continuation. The 32- and 64-bit arena variants force movement
after construction. The earlier ordinary producer is a separate control.
The handoff here covers fixed unsigned values and a UInt64 loan in the
receiver's owner. It does not establish a general view or loan ABI.

### Receiving a view

The next controls compare an explicit lexical reception with two imported
calls of the same provider. They use the receiver owner for the one
readonly Hit argument. The first reception saves 1, sees the selected
tree's updated 5 after cleanup and scores 1150 after scaling. The next
scores 750. Reading the first reception again after another write gives
1190. A named helper taking the view and the Inspect receiver agrees with the
direct method. Forwarding the two projected references as separate
arguments still stops at the owner check. TreeIdentity exercises ordinary
loans, including equal payloads at distinct targets and a shared actual
for two different owner roles.

Six more linked observations move the backing at either arena width
between delivery and use or between construction and invocation. The
failure controls observe 91, 41 and 5 with no scorer or scaler entry.
These checks cover the explicit view and two concrete calls. The generic
scoreAndScale helper and the standard infix route remain separate.

### Selecting the infix operations

From the checkout root, pass the build directory and optionally the
checked successor's path.

```sh
python3 -B workloads/level-2/cap-operations/infix.py build
python3 -B workloads/level-2/cap-operations/infix.py build build/checked/bin/cod-booter
```

Use the [bundled root](../../../booter/library/monad/__modu__.cod) directly.
The [migration](https://github.com/e-wrks/cod-lang/blob/656d451e169c9b67ac62444f9454a0b09e6dd34c/spec/libraries/Monad.md#migration-from-v060) removes the old bind and Boolean
operator families. The root exports `Ordinary` and implements `Monad[Ordinary]`.
The child owns both operation declarations and their fixities.

```cod
export import "./Operations.cod" { Monad, Alternative, (>>=), (<|>) }
```

[Source § Standard operator vocabulary](https://github.com/e-wrks/cod-lang/blob/656d451e169c9b67ac62444f9454a0b09e6dd34c/spec/Source.md#standard-operator-vocabulary)
places the fixity at the defining family. The child declares left 500 for
Monad's bind and left 600 for Alternative's choice. A second declaration
at the root fails. Selection through a renamed import or a further
re-export preserves the original child and declaration. Only tests that
edit providers or declarations use a disposable library copy. A free procedure
in the root cannot supply either operation. Missing evidence reports the written
operation or alias and its defining head.

[BooleanOrChoice](BooleanOrChoice.cod) uses one false receiver. `either`
enters its second operand. Parser choice keeps false at byte zero. A rejected
literal retries and reads one byte. [Eligibility](Eligibility.cod) uses
`both(item, either(customer, supervisor))`. The [same four visits](../../level-3/boolean-retry/Desk.inc)
use teams 3, 3, 9 and 3 with results 0, 1, 1 and 0. Even a skipped
supervisor needs its duty supply. [Fault](../../level-3/boolean-retry/Fault.cod)
prepares both sides in order, throws on the left and leaves 41 unpublished by the call.

[ReceiverExits](../../level-3/boolean-retry/ReceiverExits.cod) calls the same
`either` receiver three times. Construction prints `1 2 9` before either
child enters. The first visit throws `Stop`. The second reaches `Next` and
throws `Again`. Cleanup markers 31 and 32 precede the respective handler
results 61 and 82. Both failures leave 41 intact. The last visit succeeds
on the left and publishes 1. The [infix runner](infix.py) also checks
reversed catches, repeated identity, propagation and missing handlers or
supplies, independently of the stored action in [Exits](Exits.cod).
See [CoD v0.7.1, Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#incoming-bindings-and-checked-departures).

WidthBind and PickBind run unedited. The choice controls add a provider
that returns its first or second argument. In `full <|> single >>= large`
the choice must match both producers before the bind. Their widths
disagree, so the expression fails. In `full <|> (single >>= large)` both
arms return UInt64. The two providers give 300 and 141. This control
tests grouping and the selected method. Parser retry needs its own
implementation. Neither operation falls back to Boolean
disjunction.

The direct and infix routes check parentheses around a selected operand
and around a stored result. In [Exits.cod](Exits.cod), `((x) >>= k) >>= h`
and `(>>=)((>>=)((x), k), h)` keep all three handlers and the same live
receiver. A grouped operand still needs the right owner, access and cap.
The grouped `twice` control checks entry order across a backing move.
See [v0.7.1 grouping](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Source.md#user-defined-infix-fixity)
and [action arguments](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#passability-at-an-action-parameter).

### Calling the helper

The infix script runs [Concrete](../../level-3/bind-passability/Concrete.cod)
and [Twice](../../level-3/bind-passability/Twice.cod) unchanged. Both
produce 1150 then 750. With equal tree payloads and only a different
spare identity they give 150 then 1750. The tests also exercise the two
calls of a silent scalar provider under a child cap. A missing supply at
construction is fine. Invocation after expiry fails. When both steps read
the fee, installing 3, shadowing with 7 and restoring 3 gives 47, 55, 47.

The generic declaration check retains both resolved calls in the single
return. It checks the nominal view in Concrete or the two independent
[parameter witnesses](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#passability-at-an-action-parameter)
in Twice, along with owner and exit roles. Changing only the source
of the second witness to A fails even with no caller.

The local positional application specializes the two checked constructor
calls under one selected implementation. The three arguments are prepared
before the first construction. The callee's temporary slot keeps the first
selection for the second construction. No continuation enters during this
work. The same observers used by the direct calls check the live entries,
growth and cleanup failure. No source-level helper adapter is used.
Other bodies, overloaded relays, and arbitrary higher-order calls are
outside this specialization.

### Checked exits on a stored selection

[Monad](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/libraries/Monad.md)
describes the union of the children's checked exits. In Exits.cod
one invocation site sees four different source values. The first three
throw the same payload under three different exception declarations.
Their handlers print 81, 82 and 83 respectively. The fourth succeeds
with 140. The infix runner repeats this with twice, a saved grouped
selection, reordered handlers, an outer catch and a separate child cap.
Discarding a plan requires no handler. Removing any one handler while
retaining the call rejects it before provider emission or execution.
This exercises the stored result. A direct generic receiver method call
still has only one checked exception slot.

### One live receipt, two independent parameters

[Decide.cod](../../level-3/two-formals/Decide.cod) exercises
[passability at an action parameter](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#passability-at-an-action-parameter)
without calling an operator. The same loan can feed an addition by
value or an increment through a writable reference. The producer
changes the selected counter to 49, redirects the field to another
49 and flips the borrowed flag during cleanup. With the flag initially
false the increment sees the original target and gives **50 50 49 1**.
Starting true instead selects addition and gives **50 49 49 0**.
Reversing the two arguments reverses which call writes.

The checker recognizes this local three-action body with a single
regional UInt64 loan, two independently qualified inputs and a borrowed
Boolean field. It checks that the result can supply each parameter.
A readonly delivery can feed two additions. An increment must be
rejected even on the untaken path. The helper invokes the selected
actions, so a child cap's requirements are due there. The linked
observers check both calls after relocation and count the producer,
cleanup and selected arm. Failed cleanup leaves 41 pending and visits
neither arm.

The ordinary Decision control changes only declaration introducers.
The independent [concrete action-formal spelling](../../level-3/two-formals/Concrete.cod)
still stops at 22:5. These checks cover the written view-parameter
reception in Decide. Arbitrary view-parameter bodies and general
loan transport are outside this specialization.

### Placement from the other operand

[Later.cod](Later.cod) uses [bare operands](https://github.com/e-wrks/cod-lang/blob/656d451e169c9b67ac62444f9454a0b09e6dd34c/spec/libraries/Monad.md#capabilities-for-composition)
in the bundled library. In `readNote >>= message` the already
configured message establishes the owner for readNote. The latter
declares its own Fee cap. No fee is available while building the plan.
Calling the same plan under three, a nested seven and the restored
three must give 103, 107 and 103. The two linked runs move the backing
between preparation and invocation and count each entry.

The selection control uses two different implementations of choice to
exercise both returned positions with the bare rule on either side.
Neither implementation retries a failed parser. Two bare operands
without an owner and a source with a distinct cap must fail.

The same checks put a local or imported function receiver after the
bound source with `<&>`. The mapped action retains Fee through a saved
selection, a move, a renamed operator and the Plan field. The explicit
singleton request and the bare local function return 1, 0, 1 for the
test predicate. A procedure under Fee cannot serve as the mapper. A
second cap with the same requirements cannot replace Fee at the field.
Use `action pair in g = readCopy <|> readRoute` to supply placement
when both names are bare. The provision of g cannot relocate an
already selected operand from another region.
