# Native action bind experiment

**The imported generic helper is blocked at specialization.** The private
compiler accepts its signature, checks the implementation against the
required operation, and distinguishes selected from missing evidence.
Neither family executes the generic relay. The executable parser examples
below use separately identified, narrower contracts.

This is an experiment from e7ba881. [CoD v0.4.0, binding one argument](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Monad.md#binding-one-argument)
governs the ordinary control. The [single-parameter trial](https://github.com/e-wrks/cod-lang/blob/311679a/design/ActionReceiverConstraints.md#the-single-parameter-test),
[choice and sequencing](https://github.com/e-wrks/cod-lang/blob/311679a/spec/libraries/Monad.md#choice-and-sequencing-in-the-trial)
and [prerequisite ranking](https://github.com/e-wrks/cod-lang/blob/26327f8/design/CapabilitySelection.md#selection-with-a-single-computation-family)
are draft proposals. The companion readings are [EffectfulLambda](https://github.com/e-wrks/cod-effects/blob/4f5aa8e/papers/EffectfulLambda.md)
and [OsOP](https://github.com/e-wrks/cod-effects/blob/5ec44c2/papers/OsOP.md).
The installation, public libraries and earlier experiments are unchanged.

## Reproduce

Use the seed checkout with the 1259b0c installation, a free private build
slot, the pinned SDK and GHC with Megaparsec 9.8.3. Supply a new path outside
the checkout. Both generated C provider files are compared before linking.
The seed translates the patched booter. The private booter reads the trials.

```bash
set -eu
ulimit -s 65536
q=workloads/level-3/native-action-bind
out=/ws/EvtWorks/cod-stages/native-action-bind-replay
bash "$q/build.sh" "$out"
export TMPDIR="$out"
mkdir "$out/effects"
git -C ../cod-effects archive 06e46989e8e5bf4ede2e4d5331b23ecc9227aa6b \
    applications/monad papers/examples | tar -xC "$out/effects"
tool="$out/bin/cod-booter"
python3 -B "$q/check.py" "$tool" "$out/effects"
bash "$q/neighbors.sh" "$tool"
python3 -B "$q/rank.py" "$tool"
bash "$q/../action-capabilities/units.sh" "$tool"
bash "$q/grammar.sh" "$out/effects/papers/examples" "$tool"
bash "$q/split.sh" "$tool"
bash "$q/../composition/check.sh" "$out/effects/papers/examples" build/checked/bin/cod-booter
```

The checked run matched 50 focused, 51 neighboring, ten ranking and one
split consumer cases in all three modes (declarations, C provider generation
and hosting), including the expected stops. The unit controls run separately.
The manifest script checks the probe through hosting and the complete edits
through linked objects. Earlier Haskell models remain [separate controls](../action-contracts/README.md).
The shipment and BoundPayload sources are identical at 06e4698 and 4f5aa8e.

## Where the native call stops

[Run](native/Run.cod) selects both the abstract marker and its implementation.
The three prepared inputs are actions in one actual G. [Twice](native/Twice.cod)
imports only Monad and its operation. No generated replacement of this
helper is used. Run just the discriminators with the following command.

```bash
python3 -B "$q/check.py" "$tool" "$out/effects" Head Ordinary Twice \
    Missing OrdinaryDemand ParsingDemand OneBindUse IdentityUse \
    DirectOne ConcreteOne ConcreteTwo Carrier
```

* The [patch](compiler.patch) retains the separate head parameter and method
  parameters. It compares the action rows, inputs, result, owner roles and
  departure binders by corresponding declaration. The ordinary and parsing
  headers are independent of client use. Renaming a method binder passes.
  Changed input, result, family, owner access, repeated or missing departure
  fail at the signature. These are declaration checks. The compiler still
  defers or leaves unsupported generic bodies unproved.
* The caller infers the family from the supplied action views and checks
  repeated occurrences. The private subset accepts a single head demand,
  a single generic method candidate, scalar value slots and named families.
  The checked block survives import. Omitting its selection gives missing
  evidence. Wrong slot, mixed family and foreign owner each fail at the
  call. With the selection, both demands reach the missing completed body
  at Run 22:21. [Parsing](native/Parsing.cod) tests publication and selection
  only. Its Step and Pick have no invocation bodies. The direct infix
  operation still enters ordinary knowhow matching and reports no match.
* [OneBind](native/OneBind.cod) and even [Identity](native/Identity.cod)
  stop at generic instantiation. Independently, taking [Ordinary](native/Ordinary.cod)
  out of its block as a generic free operation and returning its action
  local fails body completion. Returning the concrete loan to Bound instead
  gives 41 through one call and through two nested calls. This exposes the
  receiver type. [Triple](native/Triple.cod) uses a different return type
  again. The 17-line worker and [18-line consumer](native/Carrier.cod) run
  Boolean to UInt64 to Boolean and print 10, 20, 30, 41.
* In GenericInterfaces, a failed append_body_block resets the executable
  rows to body_first. UnprovedMethodBody is retained in the signature.
  At the selected use OperandChecking now passes the requirement through
  read_generic_signature and select_knowhow_requirement. The existing
  field-operation check stops the two-call case. apply_generic_result
  handles product loans and scalar results, with no corresponding path to
  materialize the returned action from the chosen implementation. The
  receiver invocation plan in GenericBodyChecking can already call stored
  fields and return an action. It does not compose those generic factory
  activations for the relay.

**Decision needed.** Extending the native route requires a checked generic
body operation for producing an action, retaining the selected entry,
per-call method substitutions, invocation effects and surviving owner
through a second required call. Both callers and lowering need that same
result. An opaque action can hide the two concrete receivers. Exposing
Bound instead changes the public result. Supporting a wider compiler
project or accepting the concrete carrier limitation is a review decision.
No source change to the language follows from the diagnostic alone.

For comparison, [check.py](check.py) also reruns the earlier finite library
in isolation. The generated 18-line relay rejects the result-changing
call for each family. Duplicating the two workers and their public
forwarders gives 34 lines and passes both traced and silent versions.
The traced library still has six bind bodies in 177 lines, with a 56-line
consumer. The two completed predicate pairs visit 10,20,20,30, the
three-leaf chain visits 10,20,30 and the accepted parser stops at 10.
Integer parser choice gives 0 or 7 according to operand order. That
library still uses its historical Boolean policy. It is never installed.

## Binding and ranking boundaries

[Count](native/Count.cod) checks P.size and the stored action in both
parent orders. The marker trial excludes an imported named requirement
from the empty marker comparison. A concrete composed product carries
one directly written nominal parent. This does not compute overlap of
arbitrary operations on a completed type graph. Two empty competing
presentations still reject even unused. The previous hidden producers,
mixed deliveries, rebind, moved fields, supply, shadowing, restoration,
nested rejection, cleanup and visible unused overload run in
[neighbors.sh](neighbors.sh). The linked observer confirms movement in
both actual owner widths.

The combined Parser head with prerequisites still fails declaration intake.
[Ranking](rank.py) separates the reference closure from native choice.
Recover requires Parser, which in turn requires Monad and Alternative.
Against Monad alone, writing only Recover or writing the first edge
ties. Spelling the transitive set gives 71 in both orders. Missing supply
then fails. With only parents available the ordinary method gives 41.
The earlier Parser comparison also gives 42 after changing the supply.
The native compiler sees explicit lists in these controls. Automatic
head expansion, per-operation coherence in general and inferred environments
for the proposed implementation blocks remain open.

## Explicit binding and parser policy

The ordinary library copy replaces Boolean disjunction with either and
removes its infix declaration. Shipment changes one import and one call.
All [31 lines](shipping/expected) match including borrowed input and join.
[Eligibility](shipping/Eligibility.cod) constructs before supply and
separately exercises the private call omitted by shipment.

| Stock, approval, duty | Invocations then result |
| --- | --- |
| 011 | 51 0 |
| 111 | 51 52 1 |
| 101 | 51 52 53 1 |
| 100 | 51 52 53 0 |

The original [bound input](https://github.com/e-wrks/cod-effects/blob/06e4698/papers/examples/BoundPayload.cod),
a named residual and [two explicit leading bindings](parser/TwiceBound.cod)
all give 3, 3, 2 across rebinding. Supplying an action as the integer or
omitting the parser environment fails. Adding a third parameter and
binding two before sequencing stops at generic instantiation.

[Packets](parser/Packets.cod) uses the imported ordinary bind, a rejecting
decimal action, a continuation adapter with continue_with, and the
existing [guard](../transfer-manifest/authoring/reject/Reject.cod).
Its 106 lines include context, the adapters and observer. The raw payload
gives EmptySuccess on 0xx with end 3 and EmptyFailure on 2xx with end 1.
The adapter checks ConsumedSuccess and ConsumedFailure at 1 before
the enclosing guard can normalize either outcome. A successful false
does not retry. Only a whole attempt lets the fallback consume the 2
from zero. A malformed count enters no payload. The short 3xx enters
once and fails at 3. The parser policy here lives in the adapter and
guard, outside the generic required operation.

[Sequence](parser/Sequence.cod) uses a private left rank of 700 for
both draft operators and explicit parentheses. [Brackets](parser/Brackets.cod)
actually runs `((open *> size) <* finish) <|> extra`. It keeps the
decimal across real delimiters, then reads that many bytes. The five
[checks](parser/Use.cod) return 2 and 0, then errors at 5, 1 and 2.
Entering the alternative would assert. This uses 54 library lines, 54
grammar and runner lines and seven client lines. The result is fixed
to UInt64. Each private prefix has its own monad, with no Boolean fallback.

## Five alternatives and recovery

[Grammar](grammar.sh) applies the [base edit](parser/manifest.diff), the
[copy edit](parser/copy.diff) and the existing reorder and flip patches.
The [operator](parser/Choice.cod) uses ordinary ordered_choice with a fresh
checkpoint per invocation. Every leaf returns false. The session decides
whether to retry. The old exchange and private Boolean stop bit disappear.
The operator executes inside the same private monad module as the grammar.
The external program imports preparation, the retained plan and the runner.
[Moving composition across that boundary](parser/Prepare.cod) requires five
plan wrappers and a [different operation](parser/split.diff). It fails
at the operator's borrowed Plan result, 225:51 code 4, in all three modes.
This limits the claim of independent application composition.

The 15 probes and the edited corpus agree with Megaparsec 9.8.3. On
`frame dispatch ?` only the equals sign is expected at byte 15. Recovery
keeps the alias at [17,42). Reversing inline and reference changes a
valid payload at [16,20) to an equals error at 12 and keeps [21,46).
The smaller configured limit fails at 14. The two runs have fresh P and
independent output N. The completed result survives closing P. Only the
winner publishes after the terminator. The runner supplies writable P
and grammar G during construction, a borrowed G at invocation, readonly
source S and writable targets under the separate output role.

| Nonblank lines including comments | Base | Copy | Reorder |
| --- | ---: | ---: | ---: |
| Current Manifest | 180 | 192 | 192 |
| Earlier configured Manifest | 180 | 191 | 191 |
| Earlier procedural Manifest | 90 | 104 | 104 |
| Haskell including report and driver | 313 | 320 | 320 |

The copy edit adds 13 and removes one line. Reordering replaces one.
Current support adds the 25-line fixed operator. The old configured
alternative helper was 63 lines plus the ordinary Boolean disjunction.
Both reuse InlineFrame 90, FrameReference 7, Route 7, ManifestTokens 40,
Reject 72, Edits 149 and Observe 143. The Haskell copy file includes 202
report and driver lines. Whole files have different responsibilities.

| Linked copy reader | Earlier configured | Private concrete choice |
| --- | ---: | ---: |
| P reservations per run | 281 | 260 |
| P requested bytes at owner 32 | 8376 | 7200 |
| P requested bytes at owner 64 | 9776 | 8600 |
| G reservations / requested bytes | 13 / 166 | 13 / 166 |
| N reservations / requested bytes | 3 / 144 | 3 / 144 |

These are the wrapped storage observations on the same input at this
checkout. They do not establish a timing or stack improvement.
