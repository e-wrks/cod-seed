# Choosing a seal operation and composing a parser

Private experiment for [cod-lang #73](https://github.com/e-wrks/cod-lang/issues/73) and [cod-effects #27](https://github.com/e-wrks/cod-effects/issues/27).
The released baseline is v0.4.0 [Calls](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#argument-binding-and-defaults) and [Monad](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Monad.md#operation-families).
The trial uses [working relations](https://github.com/e-wrks/cod-lang/blob/f5ef0d1/spec/Calls.md#knowhow-relations),
[proposed specificity](https://github.com/e-wrks/cod-lang/blob/b926845/spec/Calls.md#proposed-specificity-for-declared-knowhow-constraints),
[receiver constraints](https://github.com/e-wrks/cod-lang/blob/c69719e/design/ActionReceiverConstraints.md)
and [the paper](https://github.com/e-wrks/cod-effects/blob/c024eba/papers/EffectfulLambda.md).
The installed compiler, language and public libraries stay unchanged.

**Finding.** For the two borrowed seals, strict inclusion chooses the joint method and leaves unrelated capabilities incomparable. That rule alone cannot protect a Boolean parser. A more specific Boolean operand can win earlier. In the separate typed prototype that choice retries a successful false, changing both the result and the trace. A published promise to invoke also gives insufficient evidence for further parser choice.

## Replay

Start in the seed root with the e2a859b installation, its SDK, the companion Git objects at c024eba, and GHC 9.10.3 with Megaparsec 9.8.3 registered. Use a new private output path. The first command after setup applies the [prior trial](../action-receivers/trial/compiler.patch) and [this patch](compiler.patch) to an archive, translates it with the seed, compares both generated provider files and links at O0. Do not apply these patches to the primary checkout.

```sh
ulimit -s 65536
dir=workloads/level-3/capability-selection
out=$(mktemp -d)
export TMPDIR=$out
bash "$dir/build.sh" "$out/private"
tool=$out/private/bin/cod-booter
bash "$dir/controls.sh" "$tool" ../cod-effects
python3 "$dir/check.py" "$tool"
bash "$dir/operator.sh" "$tool"
bash "$dir/host/check.sh"
```

[controls.sh](controls.sh) runs the paper inputs from the archive and the earlier CoD controls. [check.py](check.py) checks 86 cases, including explicit limits, in declarations, provider generation and hosting. [operator.sh](operator.sh) changes a second temporary library only. [host/check.sh](host/check.sh) uses GHC only. The host trial has its own representations and costs. All scripts use the default compiler pointer width. Existing movement and parser tests vary the actual regions.

## What ran in CoD

The [22 inputs](https://github.com/e-wrks/cod-effects/blob/c024eba/papers/examples/CapabilitySelection.sh) give four executions, one missing proof and 17 limits on the installed checked booter. Candidate mode matched every prediction in checking and hosting. E is the seal library's equality. C compares the scan with the manifest and D compares in the opposite direction.

| Methods offered | With E only | With E and C | Why it matters |
| --- | --- | --- | --- |
| E and EC | 1 | 3 | Eligibility alone leaves two methods in the last column of results. |
| E and C | 1 | Ambiguous | Neither set contains the other. |
| E, C and EC | 1 | 3 | The joint method dominates both. |
| E and CD | 1 by inspection | With D too, ambiguous | Counting would choose CD, marker 5. The driver tests the three-proof case. |

In the joint body, calling `cross_eq` on serials 16 and 17 returns false (driver 0). Calling `cross_cmp` instead returns LT (41). Both work with either requirement order. A selected equality procedure reading `@threshold` gives 41 at 16 and 0 at 17. Omitting the supply fails. A function cannot use that procedure. The incompatible body, wrong result, division by zero and ambiguous comparison evidence never run the simpler method. The division reports the selected Route source. A body needing **both** operations hits the specialization limit.

The [vendor](../../level-2/knowhow/relations/Vendor.cod) supplies a discriminator for implication. With no plant override, HasSerial can supply SameSeal. Making that implication count as specificity could select the serial method. With the plant override, SameSeal can hold even without HasSerial. Inclusion leaves the individual methods tied in both worlds with both proofs. Selecting the plant alone gives 2. Declaring both requirements wins over just HasSerial. Forced SealMatch[T,T] reduces to SameSeal[T], so the two fixed methods duplicate each other. SealMatch[A,B] and SameSeal[A] remain distinct even when both actuals are scans. Adding the latter to the former wins. Renaming binders and selecting one head twice under aliases preserve identity. A copy in another module supplies no evidence for the original.

**Compiler scope.** The experiment intercepts imported, aligned binary calls with two readonly independent owner roles, one repeated or two ordered type binders and simple one- or two-argument positive requirements. It reuses argument inference, interface identities, the relation walk and operation selection. It accepts only this narrow alignment in the comparison. Ordinary specificity outside that path stays with the compiler. Default and ordinary ranking checks are adjacent controls, including the overlapping default rejection, five 41s through CheckSelection and 22/21/22/11 through CheckMode. There is no general mixed-specificity solver here.

The extra patch adds 232 lines and removes ten in OperandChecking plus two additions and one deletion for recognition of a knowhow operation in the standard fixity check. At a trial demand there is one scratch method row per candidate and one proof row per written requirement. Each stores the selected implementation separately. After a unique winner, the body can request one operation identity for the existing specialization. The other proof rows are temporary. There is no general retained witness tuple. Set comparisons scan the short ranges pairwise, including duplicate checks at demand. E, C and EC use three methods and four proof rows. This gives no compile-speed claim.

**Boundaries found by changing just one declaration**

* A requirement-free method followed by E reaches the imported signature or generic instantiation limit. The reverse order selects E. With only the reverse comparison missing, the working order selects the empty method. This discrepancy precedes successful execution of the ranking loop. The private patch cannot establish general order independence.
* [Conditional](native/Conditional.cod) stops at the first knowhow prerequisite. The independent seal variants E/EC, E/C and E/CD stop in both orders. GenericInterfaces.stage_implementation represents a bounded parameter using one upper bound. Competing implementation rows would need their own complete prerequisite ranges, substitutions and operation identities. Equal eligible implementation blocks should tie, whereas duplicate methods diagnose. The [typed conditional model](host/Conditions.hs) tests this distinction with explicit proof dictionaries for one aligned head. It runs both comparisons in EC, checks every declaration permutation, rejects a broken proof and contrasts eligibility and counting. Its runtime resolver gives no evidence of native conditional dispatch.
* In [the private operator trial](operator.sh) one monad family at left 600 declares a required free operation. Pcl imports the head and operation, implements the seal case and re-exports the operation. [Relay](native/Relay.cod) uses only this promise. Original, re-exported and prefix uses give 3. A missing bare selection, bad fixity and incomparable methods reject. This reduction uses a UInt64 marker. It costs 5 lines for [Monad](native/Monad.cod) including fixity, 9 for [Pcl](native/Pcl.cod), 6 for [Selection](native/Selection.cod), 3 for the relay and 19 for the driver. The concrete implementation calls the overloaded helper. Selecting C only in the client gives **1**, only in the implementation gives **3**. This wrapper fixes the interpretation too early to replace demand-site conditional selection.

## What can a parser client actually use?

| Design | CoD experiment | Independent host representation |
| --- | --- | --- |
| Named Parser[T] | [Protocol](native/Protocol.cod) fails at the result T, 2:29. [Fixed](native/Fixed.cod) with UInt64, [Price](native/Price.cod) and [the constrained caller](native/FixedRelay.cod) return 41. An applied action promise [on Parser[UInt64]](native/Packet.cod) stops at the bracket, 2:54. | An explicit parent associated with each receiver and a named readRule method. A new external type needs a nominal wrapper here. |
| Free Parses[P,T] | [Adapter](native/Adapter.cod) on the independently declared Meter reaches [Forward](native/Forward.cod) and gives 41. The sample fixes T. The operation supplies read. It cannot allocate a hidden P. | External evidence supplies parseRule for Third without a parent. The consumer sees an explicit package of a receiver and its dictionary. |
| Both | [Bridge](native/Bridge.cod) inherits the protocol rejection. Keeping the concrete result in [FixedBridge](native/FixedBridge.cod) independently stops at the applied bound, 3:37. | Named receivers use a conditional adapter. Other has a direct implementation emitting event 80 before 10. A new external receiver works separately. Two crossed specializations [overlap](host/Overlap.hs) and reject. |

The native named example costs 2 lines for the promise, 3 for Price, 4 for the forwarding call and 11 for the driver. The external example uses 2 for Meter, 3 for Parses, 5 for the adapter, 4 for forwarding and 6 for the driver. These are reductions, with different placements. Neither example hides two receivers.

Moving the real action formals into the required [Alternative](native/Alternative.cod) operation stops at 3:23, even [without on](native/ActionOnly.cod). The [common factory probe](native/Factory.cod) stops at the applied output at 12:30. Omitting the application or the entire receiver promise reaches the first field's receiver variable at 7:28. The factory probe checks signature intake only, with no invocation policy defined. A separate attempt to share the existing Grouping context across modules hits compiler scratch invalid layout on exporting the view symbol. Keeping it local passes. This is an independent compiler limit.

To go further in CoD requires checked action slots in knowhow requirements and forwarding, applied receiver descriptions in field and return contracts, and multi-premise implementation publication and selection. A hidden result also needs an explicit carrier or a public concrete wrapper. No evidence here that an invocation signature or its incoming set can reconstruct a lost capability. These limits prevent a native end-to-end comparison of the proposed operators. They do not prevent comparing the representations.

## Separate executable prototype

[MonadChoice](host/MonadChoice.hs) has one left-associative operation and no parser dependency. [Pcl](host/Pcl.hs) re-exports it, supplies the conditional parser instance and constructs `Choice l r Run t`. A choice holds two typed computations and their combining function. Both operand proofs are required at the same t. The operation selects parser behavior once and Megaparsec performs choice at invocation. [Main](host/Main.hs) compares direct syntax, a relay using just Alternative, and the concrete choose factory.

[Producer](host/Producer.hs) chooses Leaf or Other at runtime. It packs the concrete receiver with evidence behind `Packed Bool`. The independently compiled consumer gets the same public type for either branch. Each module is compiled with `ghc -c` and omitted interface pragmas, then linked. Both the erased and promised results can be invoked. Only the latter supports composition. The consumer maps Bool to Int, observes successful zero, chooses with another Int parser on either side and combines two completed results. All three builds reject Bool after the map, mixed predicate/parser, callable-only input and a result erased after composition. The nominal build rejects an unadapted Third.

The host uses Haskell's parent type family and classes to represent the two promises, plus an existential package that CoD has **not** been assumed to provide. An unwrapped result exposes the child types at the interface. Two binary choices combined again describe three choice nodes and four leaves before counting effects or result types. Packing cuts this to one public receiver at the price of the wrapper and dictionary. The concrete factory and the class operation return the same representation. One generic parser instance and one specific predicate instance suffice for this sample, with no new pair overloads. This does not establish general specificity of GHC type-class contexts or of CoD conditionals.

| Input on ab | Cursor | Sole expectation | Visits |
| --- | --- | --- | --- |
| (p or q) or r | 1 | r at 1 | 1, 2, 3 |
| p or (q or r) | 1 | ! at 2 | 1, 2, 3 |
| (p or q) or (q or r) | 1 | r at 1 | 1, 2, 2, 3 |

Inline and named forms agree. r commits after consuming a, p rewinds, and a later z miss keeps the m hint after empty success. The same runs cover all four outcomes, a nested run and an independent IO exception with one cleanup. Predicate false visits 10 then 20. A parser succeeding with false visits 10 only, apart from the deliberate override marker. In the [losing specialization](host/Broad.hs), selecting a Boolean-specific operation before the generic parser changes success to true and visits both leaves. It also accepts the erased and mixed calls. Positive evidence for predicates avoids these changes here. Opaque legacy Boolean clients would need an explicit policy or a stronger published promise.

### Costs and limits

These are author and build observations, without claims about optimized code or native object layout.

| Host variant | Pcl source lines after preprocessing | New Third support | Pcl.o bytes | Producer.o bytes |
| --- | ---: | --- | ---: | ---: |
| Nominal | 70 | Call, wrapper, parent, invocation, named method, newLeaf | 31,624 | 7,488 |
| External | 60 | Call, free instance, newLeaf | 28,216 | 7,488 |
| Bridge | 72 | Same direct adapter plus the shared nominal bridge | 33,000 | 8,056 |

Count Pcl lines with `cpp -traditional-cpp -P -DNOMINAL Pcl.hs` or EXTERNAL or BRIDGE, excluding blank lines and full-line comments. GHC 9.10.3, O0, Linux x86-64. Object counts include compiler metadata. The neutral library is 15 physical lines, Third 3 and the producer 10. The application needs one operator import via Pcl, two named subexpressions and one outer choice, with no pair-specific changes. The 95-line consumer includes the test harness, the mapper and checks of the losing alternative. Only the expected override trace changes by build. The 11-line broad fallback, 11-line overlap probe and 89-line conditional interpreter are separate controls. The host fixes the effect carrier and uses managed closures. It cannot verify CoD allocation, relocation or lifetime semantics.

[The previous CoD controls](../action-receivers/trial/check.py) ran on the private compiler, including the fourth concrete factory needed for two completed choices, receiver rebind across an observed move, insufficient authority, expiry, preparation order, failure of either operand, refused reservation, exception cleanup and supply checks. The 64 observations include located limits. The paper's alternative Pair still encounters 186 at 65:5 in both spellings. Preserve that distinct from the working concrete grouping calls. [The real dependent parsers](../composition/rejection.sh) map 2, 0 and 4 only. The 31 shipment lines match the checked installation byte for byte. These establish the existing paths independently of the host representation.

The decision for review is what a public result should promise and who pays to retain it. The concrete representation is enough for known receivers. Hiding a receiver requires a carrier with accessible operations. Selecting the bridging design also requires an overlap rule. The nominal example uses a named member throughout. The external experiment only varies the optional parser protocol. No existing required named capability is changed.
