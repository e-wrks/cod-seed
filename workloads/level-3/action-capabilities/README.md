# What survives the next action operator?

Private experiment from [1259b0c](https://github.com/e-wrks/cod-seed/commit/1259b0c).
The proposals are [#72, action binding](https://github.com/e-wrks/cod-lang/blob/161eac0/spec/Calls.md#proposed-capability-contracts-for-actions),
[Monad](https://github.com/e-wrks/cod-lang/blob/161eac0/spec/libraries/Monad.md#proposed-capabilities-for-composition),
[Capability](https://github.com/e-wrks/cod-lang/blob/161eac0/docs/Glossary.md#capability)
and [the second operator](https://github.com/e-wrks/cod-lang/blob/161eac0/design/ActionReceiverConstraints.md#what-the-second-operator-needs).
The [#29 reference](https://github.com/e-wrks/cod-effects/blob/ad900fb/papers/OsOP.md),
[#74 specificity](https://github.com/e-wrks/cod-lang/blob/b926845/design/CapabilitySelection.md)
and [b27eb80](../capability-selection) are comparison controls.
Released [v0.4.0 action rules](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage)
and [operation families](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Monad.md#operation-families) remain in effect.
All compiler and library edits here apply to temporary copies.

**Finding.** The private CoD compiler can keep choosing after a change of receiver,
a stored replacement and a change of result type. The closed library pays for
six bind methods and two versions of the helper. A single helper relying only
on Monad works in the separately compiled Haskell prototype. Two counterexamples
matter for review. Picking the first parent makes declaration order observable.
Publishing only invocation lets a mixed factory pass even when no client uses it.

## Reproduce

Run in the seed root with the installed 1259b0c tools, their pinned SDK, Git
objects for the cited revisions, GHC 9.10.3, ghc-heap and Megaparsec 9.8.3.
Use an empty scratch directory on the build volume. The build applies both
earlier patches and [the incremental patch](compiler.patch) to a Git archive.
It translates with the seed, checks both C provider files and links at O0.
The private compiler has no installation step.

```sh
ulimit -s 65536
d=workloads/level-3/action-capabilities
out=$(mktemp -d)
export TMPDIR=$out
bash "$d/reference.sh" ../cod-effects
bash "$d/host/check.sh"
bash "$d/build.sh" "$out/private"
tool=$out/private/bin/cod-booter
python3 -B "$d/check.py" "$tool"
bash "$d/units.sh" "$tool"
bash "$d/controls.sh" "$tool" ../cod-effects
```

[check.py](check.py) accepts case names after the tool, e.g. `Full Stored Commit Both`.
It exercises declarations, provider generation and hosting.
`MissedConflict*`, `ConflictTrace*` and `ErasedMixed` preserve the losing
observations. A green replay includes these differences. [controls.sh](controls.sh)
reuses the 86 earlier selection cases, ten operator probes, action preparation,
loan and cleanup callers, composition and grouping. The missing selection
diagnostic now says name binding failed, code 1, also on the prior patch
applied to this source revision. [reference.sh](reference.sh) reproduces nine
successes and eight rejected edits to OsOP.hs. That reference has empty
success and retryable rejection only.

## One imported choice in CoD

[Use](native/Use.cod) imports one left-associative `(<|>)` from a private
`monad`. For the two Boolean inputs both the invocation shape and @print are
the same. The compiler uses the declared direct abstract parent as a trial
marker. It retains the concrete invocation entry separately. Checked rows
for the overloaded results carry the defining action recipe and owner
mapping. Reversing the bind methods preserves the trace. The caller never
names a composite receiver. [Chains](native/Chains.cod) is the local control.

| After the first choice | Predicate | Parser |
| --- | --- | --- |
| Two identity steps, then a third leaf | true, 10 20 30 | false, 10 |
| Two identity steps, then a completed pair | true, 10 20 20 30 | false, 10 |
| Boolean → integer → Boolean, then a third leaf | true, 10 20 30 | false, 10 |
| Choose again at integer | rejected | 0 at 10, reversed 7 at 30 |

An integer predicate retains sequencing. It cannot choose at integer.
An unmapped Boolean fallback, mixed choice and a conflicting result annotation
all fail. An invocation-only annotation on the intermediate preserves selection.
The first trial passed through named intermediates and prefix calls but lost
the value of a parenthesized stored action in lowering. The final hunk
retains the same selection when lowering the group. The paired expression
in Use and the prefix controls distinguish this from choosing a policy.

**Costs.** [materialize.py](native/materialize.py) expands a fixed library
without examining the client. It writes 179 physical lines including blanks
and comments. These comprise two Boolean choices and their protocol markers,
one unsigned integer parser choice, three continuation types and six
14-line [bind specializations](native/Bind.cod.in). Each marker has identity,
to-number and back-to-Boolean binds. The [relay template](native/Twice.cod.in)
expands to 12 lines with imports. The 56-line application has three imports,
leaf declarations, regional setup and assertions. Lines 28–34 use a single
quiet [Unit](native/Unit.cod) twice in each relay. Unit is a unary identity
returning a value. In the Haskell helper each pure lifts into the same family.
The CoD scalar continuation returns B directly. Wrapping each B in a ready
action would instead require invocation or join. The unmodified
[shipment](https://github.com/e-wrks/cod-effects/blob/ad900fb/applications/monad/shipping.cod)
retains its borrowed report, selected correction, checked departure and explicit
join in filing_for_quote. The 31 lines agree on both installed stages and the
private compiler with the original library. [Explicit construction](native/CheckPure.cod)
and [contextual pure(7)](native/UnitField.cod) both give 7 before and after adding
the pcl import. The unchanged Boolean client gives 0 1 1.

The closed Boolean and integer choices model two empty successes. They use
ordered_choice and explicitly mark success. Their first result always wins.
They cannot establish parser failure or commitment. The separate controls
below exercise real consumption. No installed library acquires these overloads.

### Delivery and storage

[Producer](native/Producer.cod) uses the flag to deliver Start or Other, both
private. [Storage](native/Storage.cod) imports the factory under a new name
and the promise through a [renamed re-export](native/Policy.cod). The client
does not select either concrete type. A prepared choice retains the original
false at 10 across a field replacement and a forced backing move. A fresh
read returns true at 20. The Linux observer sees a move in each actual owner
width. The producer and consumer are modules of one CoD compilation. The
independent object boundary is tested in the host comparison.

* Producer costs 23 lines, the re-export one, and the client 28. The second
  Slot and the read into changed cost two lines. They supply a materialized
  action for replacement. The separate local rebind probes both stop at
  code 7, even with equal promises. Only the field test demonstrates replacement.
* With the growth allocation removed, seven reservations request 113 bytes in
  the grammar region, using 144 bytes with alignment at each width. Two fresh
  ParseRuns each request 120 bytes in two reservations. These are measurements
  of this caller. [The existing stored field](https://github.com/e-wrks/cod-seed/blob/1259b0c/booter/cod/semantics/GenericLayouts.cod#L154-L155)
  takes 16 bytes, with the entry tag at offset 8. Each two-action product
  therefore uses 32 bytes for those edges. The marker stays in the compiler.
* [Timing](native/Timing.cod) prints 1 51 2 52 10 41 on success. Early failure
  gives 3 53 33 0 and late failure 1 51 3 53 33 0. Each attempted input runs
  its cleanup once. Neither failure publishes the pair. The earlier controls
  retain allocation refusal, wrong owner, expiry, failed supply, kind and
  readonly checks.
* A predicate return in a parser factory fails at the return, even with an
  unused import. A wrong field initializer or replacement fails without a
  later read. Removing the written promise lets the mixed factory pass.
  A later parser use then fails. The trial cannot infer a consistent contract
  on every exit. Re-exporting the overloaded operator itself through
  [Facade](native/Facade.cod) still fails with code 11 during checking and
  an import limit in hosting. The earlier knowhow re-export remains usable.

[Dual](native/Dual.cod.in) exposes the flaw in the marker convention. Both
orders accept two unused actions. Putting Gate on the definition and Reading
on the separate conformance yields 10 20 1. Exchanging those roles yields
10 0 for the same two conformances. A binding rule must consider all eligible
presentations for the operation. [Adapt](native/Adapt.cod) spends two wrapper
types and four selections to run the very same leaf objects as predicates
and parsers. It gives 10 20 followed by 10. These explicit wrappers choose
an interpretation before use.

### Actual parsing

The trial borrows the input view and operations of [Grouping](../action-receivers/Grouping.cod).
The replay reuses the four outcome, hint and nested-run assertions from
[groups.py](../action-receivers/trial/groups.py). One closed choice factory
works for all pairs when Step and Choice both present Reading. On `ab`,
left grouping observes only r at byte 1, right grouping only ! at byte 2.
Both finish at cursor 1 in three visits. Two completed pairs give r at 1
in four visits. Named and inline forms agree.

[Sequence](native/Sequence.cod) adds a 45-line fixed Boolean bind and helper.
[Commit](native/Commit.cod) adds a 39-line caller including the attempt wrapper.
continue_with owns the transition from the first returned value to the next
step. After consuming a, missing r leaves consumed failure at byte 1 and
cursor 1 with visits 10 20. Attempt around the entire left computation
permits a fresh alternative, consuming a at cursor 1 with visits 10 20 30.
A spurious final unit would write marker 40. Neither path runs it.
These are library calls through the actual parser session. The earlier
mapping and independent cleanup controls run separately.

## Where the generic CoD route stops

[Monad](native/Monad.cod), [Basic](native/Basic.cod) and [Generic](native/Generic.cod)
retain the attempt to express the ordinary implementation and an independent
relay with ordinary type parameters. The implementation block stops at its
declaration. The isolated head stops at P on the action result. Removing
the receiver requirement still hits the action formal limit, even with fixed
Boolean terms. The minimal input is

```cod
export knowhow Relay[P] {
    export proc call(action x:[-> bool] in G) -> bool where [const owner G]
}
```

The current [formal check](../../../booter/cod/semantics/NameResolution.cod#L8661-L8676)
restricts which declarations can accept these actions. The
[knowhow head writer](../../../booter/cod/semantics/GenericInterfaces.cod#L748-L777)
records a RequiredFamily row per operation. It carries the name and declaration
but does not encode the result's capability. Lifting the intake restriction
alone cannot give the second bind the evidence it needs.
The compiler would need to admit and publish action requirements, substitute
a promised family and its result at each operation, and carry its evidence
through a conditional implementation and relay. A policy cannot be recovered
from a result type or the body of a hidden producer. The successful closed
library explicitly pays for the two versions of twice. This experiment
provides no general CoD implementation of the proposed Monad.

## Independent host comparison

[Operations](host/Operations.hs) defines Monad with only bind, and Alternative
with one choice operator. [Twice](host/Twice.hs) imports only the required
bind and has no parser dependency. [Family](host/Family.hs) adds parser
sequencing, the choice implementation, a concrete factory, a relay and
an explicitly ordinary-only boundary. The action family is a nominal index
on a Haskell type constructor. [Factory](host/Factory.hs) returns either a
public wrapper or an existential Packed Boolean backed by two private types.
The same [consumer](host/Main.hs) uses both deliveries at runtime. Each module
is compiled with `ghc -c`, only interfaces on the search path and interface
optimization pragmas omitted.

The following variants reuse [the three protocols](../capability-selection/host/Pcl.hs).
The added Operations, Twice, Family and Factory sources are 39, 6, 51 and 33
physical lines. The 129-line application includes all test instrumentation.
Object sizes are bytes at O0 on Linux x86-64 with GHC 9.10.3 and Megaparsec 9.8.3.
They include metadata. The separate heap probe and negative modules are excluded.

| Presentation | Adding an independent receiver | Pcl.o | Factory.o | Family.o | Main.o |
| --- | --- | ---: | ---: | ---: | ---: |
| Named | Wrap Third and provide parent, call and named read | 31624 | 14656 | 17864 | 153584 |
| External | Supply a free Parses implementation for Third | 28216 | 14472 | 17864 | 153584 |
| Bridge | Reuse the named bridge or add a direct adapter | 33000 | 15648 | 18432 | 153656 |

Operations.o is 13152 and Twice.o 1952 in all three builds. Third gives false
at 70. The direct override of Other under the bridge observes 80 then 10.
The crossed overlap rejects. The wrapper selects a reading operation at
conversion. Packing instead stores a receiver with its evidence, which the
consumer applies via present. [Carrier](host/Carrier.hs) observes a two-pointer
constructor for both packages and partial applications with three outgoing
references for the examined wrappers and choices. These are shallow closure
observations. They say nothing about the retained graph or a CoD runtime ABI.

The three variants preserve the traces above, including the Boolean round trip
through an intermediate Int where predicate choice is unavailable. Mapping
changes the value to Int, then choice accepts 0 at 10 or 7 at 30 according to
operand order. The independent helper also preserves real parser commitment,
parenthesized diagnostics and the m hint on an empty success before z.
A separate IO exception runs cleanup once and bypasses retry. A nested run
returns to the original events. A replacement in an IORef preserves the
selected old package. Actual regional relocation and authority are covered
only in CoD.

[The negative builds](host/check.sh) reject mixed paths, wrong rebind even
without a read, missing evidence after explicit erasure, integer predicates,
an unresolved unit family and an attempt to coerce the policy. The Haskell
functional dependency rejects [conflicting presentations](host/Conflict.hs)
at declaration. This global restriction would be stronger than resolving
visible evidence in a CoD module world. The explicit legacy adapter admits
an independent Boolean action. Allowing every erased Boolean to retry would
reintroduce the [earlier losing result](../capability-selection/host/Broad.hs).

The remaining decision is how to publish a family-preserving operation and
handle overlapping presentations while keeping ordinary Boolean clients
usable. The comparison leaves that choice with the user.
