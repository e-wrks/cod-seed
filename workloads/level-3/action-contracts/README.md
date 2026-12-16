# What survives the next bind?

Private comparison from [6407c8d](../action-capabilities). All experimental
compiler changes apply to an archive. Keep the installed 1259b0c tools,
released [v0.4.0 Calls](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage)
and the public library unchanged.

**A single ordinary family index worked in the independently compiled control.**
It kept the same sequencing operation through a Boolean → integer → Boolean
round trip. Predicate choice was unavailable at the intermediate integer.
The private compiler can run the two policies through one imported name,
including reusing the same family marker at both result types. It still
requires specialized bodies. This distinction matters for assessing the
[first and second operators](https://github.com/e-wrks/cod-lang/blob/533a251/design/ActionReceiverConstraints.md).

## Replay

Use the repository root, installed bootstrap tools, pinned SDK and a new output
path outside the checkout. Allow one private bootstrap at a time. For the host
controls use GHC 9.10.3 with ghc-heap and Megaparsec 9.8.3 visible to ghc-pkg.
The companion Git checkout must contain the pinned objects.

```bash
q=workloads/level-3/action-contracts
out=/path/to/unused/private-prefix
bash "$q/build.sh" "$out"
tool="$out/bin/cod-booter"
python3 -B "$q/check.py" "$tool"
bash "$q/cost.sh" "$tool"
bash "$q/regress.sh" "$tool" ../cod-effects
bash "$q/reference.sh" ../cod-effects
bash "$q/index/check.sh"
bash "$q/../action-capabilities/host/check.sh"
```

[Build](build.sh) applies the three earlier private patches and
[this increment](compiler.patch), compares both generated C provider files
and links at O0. [Check](check.py) runs declarations, provider generation and
hosting for each named CoD input. A label after the compiler selects a subset.
The clean replay matched 91 programs in all three modes, including expected stops. Keep their locations and causes
separate from successes. The source and finite checks in [grouping.py](grouping.py)
and [world.py](world.py) run in Python. Only the emitted CoD goes to the booter.

## Grouping and identity

The proposed [Storage](https://github.com/e-wrks/cod-lang/blob/533a251/spec/Storage.md#proposed-data-bodies-and-method-bodies)
and [Modules](https://github.com/e-wrks/cod-lang/blob/533a251/spec/Modules.md#method-bodies-in-the-action-experiment)
examples are [Price](native/Price.cod) and [Tray](native/Tray.cod). Direct
input still reaches the record field reader and stops at the method with
code 20. The separate bounded reader preserves subject, parent, body and site
for each of these ASCII groups. It leaves the representation prefix intact.
An ordered map keeps the first parent site. Method entries have a declaration
site and signature independent of that parent. The reader handles only the
niladic subset shown, with no nested braces. It checks a consistent explicit
receiver, omitted export, private visibility, a storage edit and duplicate
definitions even before any demand. Extension permission is an input to the
model. Native imports separately test it.

- Both group orders give the alias Ticket the bytes of `4200 cents` and
  `Price(cents=4200)` through [CheckPrice](../../level-2/knowhow/rendering/CheckPrice.cod).
  The emitted foreign extension works under import and re-export. Changing
  only import to using rejects the extension. A private Tray stays unavailable.
- Tray has three groups, one field, two parents and two methods. Both
  [constrained consumers](native/CountUse.cod) and an ordinary
  [aliased call](native/CheckTray.cod) read 41 from the same size method.
  A repeated alias contributes once. A different required result fails in
  the model. Withholding is_empty permits the two size calls. Demanding the
  missing method fails. The native abstract Boolean requirement itself hits
  a separate profile limit. The emitted control checks is_empty directly.
  Two conflicting ungrouped size definitions pass unused in the booter
  and fail at the ordinary call. Early conflict checking here belongs to the
  grouping experiment.
- Repeating the first parent after the second keeps its position. Feeding
  the two resulting orders to the existing abstract tariff gives
  100, 130, 230, 260. The contradictory list fails at 8:1. The concrete
  data start still stops at the qualified method. This covers abstract C3
  separately from marker selection. No C3 rule chooses a policy.

## Native action evidence

[Calls](https://github.com/e-wrks/cod-lang/blob/533a251/spec/Calls.md#proposed-capability-contracts-for-actions)
proposes separate invocation and capability checks. This private subset
accepts `with M` on typed slots using a resolved concrete index. It rejects
combining that suffix with action `from`. The old spelling remains available
for comparison. The patch checks the selected action's invocation slots when
ranking imported overloads. It checks the selected operation's effects after
choice. The closed marker trial makes a deliberately stronger assumption
than the proposal. Each participating abstract marker denotes one policy.
Scanning local conformance sites at each nominal binding is linear in that
module's syntax size. This is a cost and an applicability limit. A production
checker would need a completed selected view with operation identities to
allow unrelated compatible capabilities on the same receiver.

- Both Dual orders now reject at the unused binding, including two separate
  conformances. [Explicit adapters](../action-capabilities/native/Adapt.cod)
  give visits 10,20 and 10. The earlier first-parent control gave two answers
  on a declaration reorder.
- [Local](native/Local.cod) uses separate relations. [Delivery](native/Delivery.cod)
  uses the older inline spelling on owner-parameterized receivers. The
  [plain owner variant](native/Promise.cod) still hits placement code 5.
  A procedure with no symbols can now use the silent contract. Target kind
  and the actual incoming set are checked separately.
- In the closed factory, the first normal delivery establishes the imported
  marker when omitted. Subsequent deliveries must agree. Publication writes
  that identity on the result recipe. The client selects only the factory
  and public index. Changing either private receiver to a predicate rejects
  at the producer, even unused, for both explicit and inferred forms.
  This covers the represented imports with known marker evidence. It cannot
  infer arbitrary common guarantees or solve recursive signatures.
- [Move](native/Move.cod) saves the previous local, changes the binding and
  verifies both selections. A field loan survives a forced backing move and
  a later replacement. The linked observer reports a move and 41 at each
  owner width. Both incompatible replacements reject without a later read,
  as does the wrong owner. An ordinary procedure name cannot supply a value.
  Bare `action x with M` and applied `with Parser[Parsing]` stop in the reader.

## One operator and one spelling of twice

[closed.py](closed.py) emits a fixed library independently of the client.
The compiler resolves each application. [Use](../action-capabilities/native/Use.cod)
now imports twice once, keeps one Gate or Reading marker across result
changes and uses a single imported left-associative choice. The silent
version runs the result assertions with the new suffix. The visit-count
version uses the earlier explicit invocation environment.

| Job | Gate | Reading |
| --- | --- | --- |
| Two identity steps and another choice | true at 10,20,30 | false at 10 |
| Two completed pairs | true at 10,20,20,30 | false at 10 |
| Through an integer and back | true at 10,20,30 | false at 10 |
| Choose while still integer | rejected | 0 at 10 or 7 at 30 in reverse |

Reversing bind declarations preserves the trace. Both mixed orders and the
wrong result fail. A direct overloaded twice with the written bind chain
still fails owner proof at Relay 6:12. Moving each worker outside that
overload permits two thin public entries. The continuation views still use
concrete Unit, ToNumber and ToBit. Both units are scalar identities. The
[shipment control](https://github.com/e-wrks/cod-effects/blob/ffc03b6/applications/monad/shipping.cod)
retains its borrowed intermediate, delayed result and explicit join. Its 31
lines agree with both installed stages. Pure and a stored unit each give 7
before and after importing pcl. The older exit, refusal, authority, movement
and grouping controls are in [regress.sh](regress.sh). The NoSupply negative
now reaches type mismatch instead of the previous generic limit.

### Where the generic path stops

The proposed [Monad](https://github.com/e-wrks/cod-lang/blob/533a251/spec/libraries/Monad.md#proposed-capabilities-for-composition)
has method-local A and B. [Monad.cod](native/Monad.cod) stops at 4:12.
[Twice.cod](native/Twice.cod) cannot consume that head. Even removing the
effect variables, bind and second action leaves an unsupported requirement.

```cod
export knowhow Run[M] {
    export proc go(action r:[-> bool] in G) -> bool where [const owner G]
}
```

A separate generic identity using `with M` fails name binding. In the
[baseline head publisher](../../../booter/cod/semantics/GenericInterfaces.cod)
stage_knowhow_head emits RequiredFamily with a name and declaration.
The [row](../../../booter/cod/graph/ModuleExportStorage.cod) has no action
result recipe. Relaxing the syntax alone cannot tell the second bind its
input signature. Native generic support would need method-level binders
and full input, result, owner and effect terms on the required operation.
Instantiate those terms twice with the same selected implementation, then
publish the resulting family independently of its private receiver. The
closed expansion is evidence of execution cost and a workaround only.

## Environment and ranking

[Scope](native/Scope.cod) constructs under @build before supplying @trace.
It gives 41,90,42,41,90,41 through shadowing, normal cleanup and a caught
bounds failure. The factory alone succeeds. Removing either required
installation rejects. A renamed symbol works and an unrelated same-spelled
one fails. [Family](native/Family.cod) uses @trace transitively only on the
unused overload. Supply around just the first call leaves the second
unproved. Supplying both or removing the other overload gives 41,42.
The existing transfer control observes the restored 1 after preparing 2,
giving 21. Removing the outer installation fails.

The native receiver relying on inference of its needs in [Environment](native/Environment.cod)
stops at 8:1. The written implementation list in Rules stops at 10:31,
code 30. [Parser](native/Parser.cod) with head prerequisites stops at 1:16.
The finite [world comparison](world.py) checks canonical declarations,
aliases, overlapping implementations, cycles, missing prerequisites, per-use
discharge before union, and the implementation-only list rule. It compares
a conservative unused superset with exact equality. The former retains
the extra demand, the latter rejects. These are open design alternatives.
The model takes checked use edges as input. It does not infer them from
arbitrary CoD bodies.

[Draft #74](https://github.com/e-wrks/cod-lang/blob/a634255/design/CapabilitySelection.md#selection-with-a-single-computation-family)
gives a discriminator. [Select](rank/Select.cod) uses two ordinary loans of
one M. The single-loan reduction still hits the generic profile. The model
writes either the literal requirements or their closure under mandatory
head prerequisites. The private compiler does the overload selection and
executes [Rules](rank/Rules.cod) in both declaration orders.

| Available evidence | Literal sets | Closed sets |
| --- | --- | --- |
| All three, @trace = 30 | ambiguous | retry gives 71 |
| All three, @trace = 1 | same incomparable sets | retry gives 42 |
| All three, missing @trace | ambiguous | missing supply at 10:15 |
| Only Monad and Alternative | ordinary in the model | ordinary gives 41 |

The pair of prerequisite proofs never implies Parser. A second alias of one
implementation has one origin. An incoherent second origin fails. The
HasSerial and SameSeal controls keep optional fallback premises out of rank.
The model expands mandatory requirements before selection. Native inference
of that expansion and the choice of which ordering rule to adopt remain open.

## Commitment and independent controls

[Observe](native/Observe.cod) records each pair as three digits, tag times
ten plus entry byte. [Assembly](commitment.py) reuses the checked session,
Boolean sequence and choice wrappers. The previous trace omitted offsets.

| Input and boundary | Outcome and cursor | Entries |
| --- | --- | --- |
| ar | consumed success 2 | (10,0) (20,1) |
| bb | empty failure 0 | (10,0) (30,0) |
| ab | consumed failure 1, only r | (10,0) (20,1) |
| ab, blind retry | empty failure 1 | (10,0) (20,1) (30,1) |
| ab, whole attempt | consumed success 1 | (10,0) (20,1) (30,0) |

The losing retry agrees on cursor and failure while changing commitment and
visits. [Nested](native/Nested.cod) runs the same bound action on ar inside
the outer ab scope. The restored outer view still records the original
failure. Adding a helper that reads @trace works with local discharge or
published supply. Underdeclaration fails even with installation and a
missing supply fails at the use. The earlier controls retain the empty
success, hints, independent rejection and cleanup. Left grouping preserves
r at 1, right grouping ! at 2, both at cursor 1. Pair of pairs gives r at
1 after four visits.

[Reference](reference.sh) runs the 14 checked [OsOP](https://github.com/e-wrks/cod-effects/blob/ffc03b6/papers/examples/OsOP.hs)
observations and eight negative edits plus the three
[CommittedBind](https://github.com/e-wrks/cod-effects/blob/2e54efc/papers/examples/CommittedBind.hs)
checks. The later [#29](https://github.com/e-wrks/cod-effects/blob/310dc40/papers/OsOP.md)
and [#28](https://github.com/e-wrks/cod-effects/blob/4442330/papers/EffectfulLambda.md)
reading pins have identical Haskell blobs.

The new [independent host control](index/check.sh) compiles the [helper](index/Twice.hs)
against only the [contracts](index/Contracts.hs), separately from the
[producer](index/Producer.hs) and [client](index/Client.hs). Its M is an
ordinary nominal index. Unary steps receive A and yield B inside one fixed
Megaparsec run type. A step yielding another action keeps it pending until
join. The same underlying sequencing works because that run already
implements commitment. The native parser path pays for continue_with and
ordered_choice. Sharing an unconditional retry loses the ab observation.
The host adds an associated Admits constraint to Alternative. Gate requires
Bool, Reading admits every result. The generic recovery caller needs that
constraint as well as Parser. All 16 printed results and ten negative edits
matched. The earlier nominal, external and bridge prototypes also passed
with 43 total negative edits, including the independent receiver and
overlap. They are separate host evidence, with different evidence carriers.

## Costs

[Measurement](cost.sh) uses the same private booter for both traced versions,
checks byte-identical visits and reservation logs and counts physical lines
including blanks. Object sizes are observations of this build.

| Cost | 6407c8d client | Current closed client |
| --- | ---: | ---: |
| Application lines | 56 | 56 |
| Generated library lines | 179 | 177 |
| Relay lines including imports | 12 | 18 |
| Bind bodies | 6 | 6 |
| Object bytes | 733104 | 734368 |
| Grammar reservations / requested / used | 31 / 779 / 816 | 31 / 779 / 816 |

Five sessions at one nesting depth and four at the next each requested
120 bytes in two reservations. The separate stored-pair observer still
sees seven reservations requesting 113 bytes and using 144 at either owner
width. A stored selected action remains 16 bytes with a tag at offset 8.
The marker is compile-time evidence. The host's 43 lines of contracts,
36 of producer, six of helper and 70 of test client produced 126128 bytes
of objects here, including 1952 for Twice. These workloads and runtimes
differ. No runtime speed or universal size conclusion follows.

Count the 235-line patch and the Python input tools separately from the
applications. The provisional group reader and tests take 163 lines,
the library expansion 50, session assembly 40 and the world and ranking
checks 217. The grouping reader, closed expansion, session assembly
and world probes are experimental support. They leave the proposed
public spelling, authority of a published implementation environment,
choice restriction and ranking policy for user review.
