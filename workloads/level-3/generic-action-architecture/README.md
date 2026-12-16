# Generic action architecture

**A single imported CoD `twice` now executes both binds.** The private booter reads
[the nine-line helper](../native-action-bind/native/Twice.cod) unchanged. With
the [original provider](../native-action-bind/native/Ordinary.cod) and its
[direct construction](native/Ordinary.cod) the caller gets 41. The same helper
also runs after a real parser step. The public tools and libraries stay at
1259b0c. This is evidence for review of a limited compiler experiment.

The ordinary controls follow [v0.4.0 Calls](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage)
and [Modules](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Modules.md#public-selectors).
The proposals are [#72, action contracts](https://github.com/e-wrks/cod-lang/blob/311679a/spec/Calls.md#proposed-capability-contracts-for-actions),
[Monad](https://github.com/e-wrks/cod-lang/blob/311679a/spec/libraries/Monad.md#proposed-capabilities-for-composition)
and [#74, selection](https://github.com/e-wrks/cod-lang/blob/26327f8/design/CapabilitySelection.md#selection-with-a-single-computation-family).
Keep [EffectfulLambda](https://github.com/e-wrks/cod-effects/blob/4f5aa8e/papers/EffectfulLambda.md)
and [OsOP](https://github.com/e-wrks/cod-effects/blob/5ec44c2/papers/OsOP.md)
as companion readings. The meaning of a family-only boundary remains open.

## Replay

Run at the seed root on the pinned Linux SDK with the private build slot free.
Use an unused output path and GHC with Megaparsec 9.8.3 visible. The build
archives the previous compiler sources and applies the historical patches
through 09de6c1 and then [this patch](compiler.patch). The installed seed
translates the private compiler. Both generated provider files must compare
byte for byte with the root build before linking.

```bash
set -eu
ulimit -s 65536
a=workloads/level-3/generic-action-architecture
out=/ws/EvtWorks/cod-stages/generic-action-architecture-replay
bash "$a/build.sh" "$out"
export TMPDIR="$out"
mkdir "$out/effects"
git -C ../cod-effects archive 06e46989e8e5bf4ede2e4d5331b23ecc9227aa6b \
    applications/monad papers/examples | tar -xC "$out/effects"
bash "$a/verify.sh" "$out/bin/cod-booter" "$out/effects"
```

[check.py](check.py) accepts individual labels after the compiler path. It
writes complete inputs into an isolated library prefix. Each case runs
declaration checking, C provider generation and hosting. Negative and profile
cases require a diagnostic. Keep [the old observations](../native-action-bind/README.md)
separate. [observations.diff](observations.diff) updates expectations for the
same callers. Its incomplete Parsing provider has no call methods. The working
provider uses the actual `Bound` method in both families.

## What executes

1. A published expression records the original formal and each required
   operation in source order. It can represent a single return of an action,
   a niladic call or a left-associated sequence on up to three positional
   action inputs. A separate path checks the sole temporary view of a freshly
   made product against the complete return recipe. Additional work cannot
   silently disappear into the short path.
2. Bind the family M using the declared contracts. Select its implementation
   for the requirement. Resolve each written operation to the selected private
   entry. Close the implementation binders separately for Boolean to UInt64
   and UInt64 to Boolean. The second input retains the first union of checked
   departures. A field has to match the family, invocation, roles and effects.
   Standalone checking uses the semantic fields. Object generation also checks
   both actual offsets, sizes and alignments.
3. Normal argument preparation records the selected targets. The private
   construction profile admits two action fields in the same regional owner,
   initialized once each from the two formals, with the product returned.
   Each step reserves 32 bytes and stores the prepared locators and tags.
   The result carries a callable view. Its invocation uses the existing
   compiler-generated receiver entry. There is no runtime lookup by spelling.
   The client never names Bound or its private type arguments.

[TraceUse](native/TraceUse.cod) prints 99 **before** 10, 20, 30 and 41.
[Checked](native/Checked.cod) exits the first continuation and gives 99,
10, 20, 41 in both families. [Variants](native/Variants.cod) changes M, A
and X separately, then together, at the same imported
[keep](../native-action-bind/native/Identity.cod). It prints 41, 17, 31.
The inferred hidden result, nested keep, forwarded loan under a const owner
and another bind all run. Construction requires owner authority. The same
loan cannot outlive its region. [Prices](native/Prices.cod) distinguishes
same-layout Price and Weight in both warm-up orders.

[Departure](native/Departure.cod) saves a forwarded action from a slot,
changes the slot and grows the region. The original enters once at 17.
Cleanup prints 90 before the handler observes 17 + 24. The fresh read enters
at 31. The complete output is 17, 90, 41, 31, 41 per owner width. Removing
only the supply or catch rejects. The linked observer forces and checks
movement at each width here and on the completed two-bind result.
The concrete slot uses the earlier explicit `on Parsing ... from (...)`
control. The generic helper uses the new `with M` form. A fully inferred
effect on that concrete slot remains outside this profile.

## Selection audit

| Producer and consumer | Difference isolated and disposition |
| --- | --- |
| Nominal binding and record views | The old syntax walk ignored imported named parents only. Collect canonical direct relationships from local bindings or the selected record and its visible relation rows. A named or empty unrelated parent leaves Counted.size and the action at 41 in both orders. Check competing action operations in one selected family and closed unary implementations, including unused bindings. A marker supplies an index only. |
| Product completion and receiver invocation | Reading the last recipe row lost the meaning of the checked parent. Use the completed parent key. Require the actual fulfilled operation at a demand. Keep the private product and its invocation entry separate from M. |
| Ordinary versus constrained operation | A bare direct bind failed until even an unused helper import reserved product storage. ModuleGraph now accounts for a selected operation with action inputs. Direct, grouped, named intermediate, renamed helper and receiving-provider cases give 41. A missing implementation still fails. |
| Signature, field and alias publication | Preserve the defining module and declaration. Two re-exports can rename the same type. Another module's identically spelled type fails. Distinct numeric brands retain their canonical identities and checked scalar backing. |
| Aligned overloads | [rank.py](rank.py) declares unary prerequisites in CoD. In both orders Recover implies Parser, which requires Monad and Alternative. The more specific method gives 71. Removing a necessary implementation gives 41. Missing supply after selection rejects. Without the edge the sets are incomparable. Fallback implications and symbol availability add no rank. |
| Other receiving worlds | The existing 78 continuation checks cover published and provider-local entries, invalid bodies, private visibility and caller order. The two tariffs give 230 and 260 in both orders. This is an independent control for legitimate differences. |

The witness comparison uses one public [Family and two hidden receivers](native/Base.cod).
The [two operation bodies](native/Ends.cod) select the first or last operand.
They are dispatch discriminators. Real parser choice is exercised separately.
Changing only the body in the same provider switches the integer result from
0 to 1, changing the driver's answer from 41 to 0. In one graph, two importing
modules see 17, 31, 17 or 31, 17, 31. Selecting both implementations in the
same view fails even without an operation call.

### Which operation crosses a module boundary?

Keep [the producer](native/Hide.cod) and [consumer](native/Cross.cod) fixed
except for the public promise, selected implementation and observed uses.

* **Family only.** The trial treats an internal use of Alternative as
  private. With the first provider, the result invokes at 17. In the opposite
  client, choosing again with 43 gives 17, 43, 17. Reversing the operands
  gives 17, 17, 17. Reversing the worlds gives 31, 31, 31 and 31, 43, 31.
  The saved invocation is stable throughout.
* **Explicit operation.** The provisional form `with Alternative[Family]`
  requires a unique selected unary implementation at publication. A reference
  to that checked block travels on the signature and operand facts. Invocation
  and keep work without importing Alternative. The independently imported
  [prefer](native/Decide.cod) can use the promised proof on the forwarded
  input and returns 17 or 31. The bare operator name remains unavailable.
  An opposite required operation rejects, in either operand order, as does
  an incompatible explicit local, unread slot initializer or later rebind.
  A matching field permits a new receiver under the same policy.

This distinction needs language review. The compiler experiment handles
one explicit closed head on a concrete family. It does not define merging of
arbitrary proof sets, implicit public guarantees from private bodies, or a
portable serialized proof. A later constraint cannot be recovered from a
receiver's invocation tag. [745315f](https://github.com/e-wrks/cod-seed/commit/745315f)
preserves the receiving-only trial before the explicit evidence comparison.

## Storage and dispatch

[profile.sh](profile.sh) links the real CoD client with the reservation
observer. G is a 32-bit-offset region on this host. All runs give 41.

| Computation | G requests | Requested bytes | Used bytes | Object bytes |
| --- | ---: | ---: | ---: | ---: |
| Invoke x | 3 | 3 | 20 | 10344 |
| keep(x) | 3 | 3 | 20 | 10520 |
| keep(keep(x)) | 3 | 3 | 20 | 10568 |
| link(x,k) | 4 | 35 | 56 | 12800 |
| twice(x,k,h) | 5 | 67 | 88 | 14896 |
| keep of twice | 5 | 67 | 88 | 14912 |

The stored field and returned selection use two words, locator and tag.
The controller is supplied separately. The prepared operation is static
in this trial. A regional field remains 16 bytes. There is no incremental
regional allocation for forwarding. These numbers do not measure time.

[micro.c](micro.c) is an independent C layout and dispatch comparison.
An explicit additional word takes the selection to 24 bytes. A combined
ordinal retains 16 bytes with four 16-byte table rows for two invocations
and two operations. Four combined dispatches perform four table lookups.
The test changes the backing, rebinds the slot and invokes the saved target.
Two bindings have identical invocation words and different operations.
Per-call static evidence suffices where each use has a fixed interpretation.
If both must travel behind the same erased contract, a combined entry or
an explicit witness distinguishes them. No heap box was required. These are
process-local indices. The persisted tags in [v0.4.0 Regions](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Regions.md#same-branch-direct-tags-in-the-booter)
are unchanged.

## Application and library boundaries

[Packets](native/Packets.cod) uses an application-owned count and payload.
The configured payload receiver owns the limit. The grammar writes
`keep(link(keep(size),take))`. The direct operator variant gives the same six
observations. The guarded step uses pcl's `continue_with` to carry consumption
into the payload. The empty payload after a zero digit succeeds consumed.
An entered short payload commits. Only attempting the whole arm permits
the fallback. A malformed count never enters the payload. The separate
leading-argument binding control retains 3, 3, 2.

[PacketsTwice.diff](PacketsTwice.diff) adds the imported two-bind helper.
Both mappers run on each success, including false, and neither runs on
failure. [Integer.diff](Integer.diff) passes the hidden mapped action to
an actual pcl ordered choice. It retains zero on success and reaches the
integer fallback of seven only on the reopened matching arm. The integer
choice is executed by pcl. The separate generic Alternative provider
in [Ends](native/Ends.cod) selects a side. It has no parser checkpoint.

The [application edit](leaves.diff) keeps the concrete leaf declarations
and the entire choice expression in Manifest. Each input passes through
the same imported keep. Compare the [copy](copy.diff), [order](reorder.diff)
and [flip](flip.diff) edits with the [reviewed imported operator](imported.diff).
Both run the hosted probes and linked limits, copy, reorder, reversed frame
and changed-limit controls against Megaparsec 9.8.3. These use the ordinary
pcl recovery and publication code. The earlier grouping difference and
nested scopes stay covered by the neighboring tests.

| Copy edit on this host | Application owns leaves | Imported concrete operator |
| --- | ---: | ---: |
| Application nonblank lines in the compared files | 194 | 15 |
| Support in those files | 24 | 215 |
| Extra shared keep | 2 | 0 |
| G requests / bytes | 13 / 166 | 17 / 230 |
| P requests / bytes at 32 | 260 / 7200 | 260 / 7200 |
| P requests / bytes at 64 | 260 / 8600 | 260 / 8600 |
| N requests / bytes | 3 / 144 | 3 / 144 |
| Object bytes | 1004384 | 1014704 |

These counts exclude common helper modules and drivers. Application and
support total 206 lines before copy and 218 afterwards in the first variant.
The second uses 202 then 215 library lines plus 15 in Prepare. Both change
one line for reorder. The matched Haskell driver counts 313 then 320 lines
with different support boundaries. Four extra Plan holders account for the
64 extra G bytes. Both versions require writable grammar storage for building
the pairs, readonly source, scratch for checkpoints and drafts, and separate
surviving output. The new fixed-provider example costs 16 lines for one
implementation, plus the 15-line two-head vocabulary and shared relays of
two, eight and nine lines for keep, link and twice. The old 18-line relay
and its 34-line expansion remain comparison cases.

### Remaining limits and decisions

* The proposed generic action representation handles scalar results,
  including numeric brands for forwarding. Explicit call clauses stop at
  their use, including a nested product argument. A receiving import of
  the generic helper stops at that import. Source selection runs the generic
  helper. Receiving import of the provider itself runs. The reader still
  needs a public recipe for the receiving interpretation of the helper.
* The private implementation admits direct parent indices and closed
  unary promises. It bounds the local index list at 16, with a located
  limit on exhaustion. Prerequisite expansion checks aligned unary edges
  on earlier or imported heads within the overload trial. It reserves 16
  proof terms per written constraint in aggregate. Arbitrary recursive
  implications, multi-head action packages and general polymorphic bodies
  are outside the result. The closed view and local syntax scans remain a
  compile-time cost. The experiment includes no production time claim.
* To reproduce the remaining generic body boundary, change only
  `return self.left()` in Ends to
  `if (true) { return self.left() }; return self.right()`. The use stops
  with code 186. Delegating to a generic helper encounters a separate
  signature gate. A general imported parser Alternative needs a checked
  representation of the checkpoint, both child invocations, their context
  and their exits. Short-circuiting a Boolean would discard successful false.
* The original split returning ref Plan stops with code 4. The reviewed
  imported operator uses the application procedure and extra holders.
  Moving the infix declaration alone to Manifest fails its required monad
  identity check. The application-owned variant calls a named concrete
  `choose_rule` nested in written order in the same unit as the private
  session symbol. This retains the actual grammar edits and costs the local
  adapter. Sharing an imported generic checkpoint implementation with
  hidden application-owned context remains open.
* No language adoption, installed compiler replacement, saved-format
  change or production parser work. The experiment does not establish a
  new seed source profile or a self-hosted release.

### Verification record

The clean private build regenerated the same changed sources and LLVM as
the development build after replacing the absolute compilation root in
diagnostic strings. Both builds matched the installed C providers. Exercised
103 focused, 17 prerequisite, 50 historical and 51 neighboring cases in three
modes, including intended diagnostics, plus the movement, storage, split,
unit, 78 qualified continuation checks and both full grammar variants.
Both shipment runs preserved the 31 outputs. The eligibility paths separately
gave 51/0, 51/52/1, 51/52/53/1 and 51/52/53/0. The micro-dispatch
control was compiled independently with Clang. The installed seed, both
booters and both runtime archives retained their original SHA-256 hashes.
