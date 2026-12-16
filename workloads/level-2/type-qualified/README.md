# Type-qualified tariff methods

A carrier publishes a minimum price before it has an order. These small
modules distinguish method selection from constructing or borrowing a parcel.
See [type-qualified methods and C3](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#c3-for-type-qualified-calls).

Run from this directory with a matching booter and library. The checkout
drivers vary the regional pointer width themselves. Use both commands for
rejection cases too.

```sh
cod-booter --check-declarations Inherited.cod
cod-booter --run Inherited.cod
```

| Entry | Expected observation |
| --- | --- |
| Parents | A later type alias supplies the first parent. |
| Local | Two qualified function calls give 100, then a procedure prints 130. |
| Client | The free minimum gives 99. The required instance member gives 41 for each input width. The qualified minimum gives 100. |
| Inherited | 30, 2, 30, 2, 2, 100. Switching the direct parents changes the first method. Aliases and singleton inheritance preserve it. |
| Diamond | 200. Peak supplies the method before the shared base, even though Handling comes first. |
| Separate | 30, 2. A join with independent families can exist while the two branches are used directly. |
| Departure | 41. The selected implementation fails its bounds check before the assignment completes. |
| Tariff | 100, 130, 230, 260. Handling adds 30 and Peak doubles. Each cooperative call uses the original starting type. |
| ChainDeparture | A bounds failure in the second chain leaves the first charge of 130 intact. |

Cycle, Repeated, DirectOrder and Opposite reject invalid parent orders even
when unused. Duplicate declares the same method through a synonym. Marker
tries to declare the exact qualification marker as an infix operator.
NoFallback and Absent each lack an implementation in the required family.
Kind and BadProc call a procedure from a function. BadProc has a later
function available in the same order.

EmptyCommon rejects the demand on line 9. The qualifier note resolves
`Published` to this module's `Combined`. The two further notes refer to the
introductions on lines 7 and 8. A shared ancestor without a method cannot
supply a common family.

MissingSuccessor demands a cooperative call on the root itself. BadSuccessor
first demands Handling alone, which can call Standard. Starting at
HolidayParcel instead would call Peak, a procedure, from that same function.
Both programs must be rejected.

ChargeTotal checks and runs through the imported `rates()` function in
Charges. Its three calls give 130 + 230 + 260 = 620. ChargeFailure uses
the same caller with FailingCharges. Only the second call can reach Peak.
The hosted caller catches its bounds failure and prints 41. Standalone
checking currently rejects the import at 6:21 because the scalar signature
cannot carry that possible bounds failure. Reversing the two calls in
FailingCharges must preserve both observations.

FreshAlias calls `super(Listed)::minimum()` where Listed names Standard.
It prints 135, 135, 105, 200. In the first call, starting over at Standard
skips Peak and adds 5 then 30 to 100. Calling `super::minimum()` in that
same spot instead gives 235, 135, 105, 200. SelfAlias resolves Listed
to Handling itself and rejects. Sibling rejects Peak because it is only
a sibling of Handling in the combined order.

ProcTrace emits a marker on entry to BaseRate (1), Handling (2) and
Peak (3). The caller prints each charge after the chain returns.

| Starting type | Markers | Charge |
| --- | --- | --- |
| BaseRate | 1 | 100 |
| Handling | 2, 1 | 130 |
| HolidayParcel | 2, 3, 1 | 230 |
| PeakWithHandling | 3, 2, 1 | 260 |

Widening and Incomparable exercise the ordinary overload selector used for
explicit arguments. Widening prints 1 and 2 once in order, then 455 after
widening the second argument. A small UInt64 stays wide and gives 362.
When both unary signatures need widening, UInt32 wins for a UInt8 input
(385). A UInt64 input selects UInt64 (102). Incomparable rejects the pair
because each mixed signature is more specific on only one argument.

ByZone prints 1, 202, 132, 202, 132. Evaluating the zone count prints 1
once. The later exact UInt8 signature wins over a widening to UInt64.
ChargePairs prints 100, 130, 200, 260 for the four argument-type pairs.
AmbiguousCharge leaves out the joint UInt8 winner. Each mixed signature
is narrower in just one position, so the call must diagnose ambiguity.

PeerCharges prints 132, 102, 202, 102. Within the family introduced by
BaseRate, both siblings add a UInt8 method. Handling supplies a procedure
and Peak a function. The first parent wins for that signature, independent
of declaration order. The UInt64 method remains available in both orders.

Published prints 100 and 130. Tariff requires a minimum charge, BaseRate
supplies the default and Published repeats the requirement. The call on
Published and the cooperative call from Handling both reach BaseRate.
Unpriced inherits only the requirement. Its declaration is valid in
Published, and its call in Unpriced fails for lack of an implementation.

PriceContract prints 100. Advertised requires a function, and the first
body in the order is Fixed's function. Calculated's later procedure stays
unused. BadOffer puts Calculated first. Its procedure fails the contract
even though the caller may invoke procedures and Fixed is available.

The shop directory checks public type methods across module boundaries.
Run the commands above from that directory with these entry names.

* ShopAll prints 12 from the stored month, 130 from the type selected as
  December, 90 from the adjacent Daily type, and 99 from the free minimum.
* ViaLocal prints 130 using the type re-exported as Special. It creates
  no policy or order.
* Unlisted has its own field and the Tariff conformance. It has no
  implementation of the required method. Its call must fail even though
  two neighboring types supply that name.
* Counter prints 130, 90, 130, 90. Checkout infers the type from the policy
  loan and calls T::minimum() through the Tariff bound. Changing the
  region width and the stored month leaves each policy's minimum intact.
* SellAbsent calls the same generic function on Unlisted. The diagnostic
  should identify the required Tariff::minimum() from Catalog.
* KeepCharge prints 41 under --run. The selected calculation reads past
  the end of a one-byte string. The caller catches IndexOutOfBoundsError
  before the assignment changes its previous charge. Standalone declaration
  checking currently cannot import this bounds-fault summary.
* ThroughOffer prints 12, 130 and 130. Offer re-exports the record and
  its abstract contract under new names with compact export import
  declarations. The field, direct type call and generic call all use
  their original definitions. ViaLocal keeps the separate export form.

The public directory checks qualified calls through imported abstract
types. Run each client from there with the same commands.

* CheckPrices prints 130 and 200 through two re-exported types with
  opposite parent order. Delayed prints 200 because Peak precedes the
  shared BaseRate in the complete order. Solo also prints 200.
* CheckSolo prints 100 through two single-parent links. Its provider
  contains neither a join nor a call to the method.
* Branches prints 130 and 200. In this provider the parents introduced
  separate families. Conflict must diagnose both introductions at the
  demand through Special, even with a 300 implementation on the join.

## Receiving-world acceptance

The [parcel clients](public/parcel) select views of one Parcel.
Under [Modules § A type in the receiving module world](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Modules.md#a-type-in-the-receiving-module-world)
all aliases share a final list of abstract parents. Repeat Both and
Reverse with `import` in place of each Parcel `using`. Keep the aliases.
Run both commands at both widths.

* Offer prints 130. Derived prints 130 twice because ViaBase contributes
  no body before Handling in the C3 order. Unused reads 17 from Parcel.
* Both prints 130 twice. Reverse prints 200 twice. The first eligible
  parent in written order comes first in the final list.
* Three prints 200 twice. Peak remains first and ExpressHandling must
  precede Handling.
* Winner must reject the composition even with the two calls removed.
  Its list is CombinedService, Peak, Handling. CombinedService requires
  Handling before Peak. Its own body cannot resolve this conflict.
* [Consistent](public/parcel/Consistent.cod) exchanges only the first
  two selections. Its list is CombinedService, Handling, Peak and both
  calls print 230.
* ReadOnly must reject the attempted extension through a using selection.
* local/Published prints 130 then 100. The adapter's private conformance
  applies to its own earlier call. Its client selects the original Parcel.

[UnusedWinner](public/parcel/UnusedWinner.cod) checks composition with no call.
The last selection reports the conflict. The diagnostic identifies the
contributing selections and the original type behind the aliases.

The [seasonal rates](public/parcel/seasonal) start with a declared
Handling parent. [PeakOnly](public/parcel/seasonal/PeakOnly.cod) contributes
Peak after it. In [Seasonal](public/parcel/seasonal/Seasonal.cod),
ExpressHandling must precede Handling. That leaves Peak first, followed
by ExpressHandling, then Handling. The position of the original parent
must survive publication.

* [Plain](public/parcel/seasonal/Plain.cod) gives 130 twice.
* [Again](public/parcel/seasonal/Again.cod) gives 200 twice through the
  enriched view and the original shipment spelling in the same client.
* [Conflict](public/parcel/seasonal/Conflict.cod) and
  [ReverseConflict](public/parcel/seasonal/ReverseConflict.cod) reject
  without a call. The lists disagree on the order of Handling and Peak.

For the local variant, use a scratch copy of the seasonal directory
and its relative Rates dependency. Replace Shipment with these four lines.
Select only its Parcel in a client and print `Parcel::minimum()`.

```cod
using "./../../Rates.cod" { Handling, Peak, ExpressHandling }
export data Parcel <: Handling { grams:UInt64 }
data Parcel <: Peak;
data Parcel <: ExpressHandling;
```

Expect 200, then 145 with the two additions reversed. From the original
four lines replace ExpressHandling with CombinedService in both places
and expect 230. Then swap Handling and Peak on lines 2 and 3. Expect
an inconsistent order at 4:1 with notes at 2:8 and 3:1. The declared
parent contributes once and every local addition keeps its own site.
[CoD v0.4.0, A type in the receiving module world](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Modules.md#a-type-in-the-receiving-module-world)

These imported bodies are independent niladic functions. The local
Tariff and ChainDeparture examples exercise cooperative calls separately.

## Generic checkout in two receiving modules

[Checkout](public/parcel/checkout/Checkout.cod) accepts a policy under
the original BaseRate bound. Both clients pass the same Parcel type.
Each client selects Handling and Peak in its own order. The command
imports only their procedures, so the two views remain separate.

* [FirstPacked](public/parcel/checkout/FirstPacked.cod) prints
  130, 130, 200, 200. [FirstTimed](public/parcel/checkout/FirstTimed.cod)
  prints 200, 200, 130, 130. Reverse just the order of imports and keep
  the results in call order. The charge is independent of weight and
  regional pointer width.
* Return `77:UInt64` in Checkout. All four charges become 77. Replacing
  both adapter paths in the second client with `./../Shipment.cod` must
  still fail at the bound, even after the first client succeeds.
* With the original body, a single Handling selection gives 130 and
  ViaBase alone inherits 100. Keep [SellAbsent](shop/SellAbsent.cod)
  as the separate missing-implementation check.
* [Joined](public/parcel/checkout/Joined.cod) prints 230 four times.
  CombinedService inherits BaseRate through two parents. Both the
  qualified call and Checkout must enter its override. Keep the result
  when selecting only CombinedService and using its alias throughout.
  Substituting a separate hierarchy with identically named types must
  fail the original BaseRate bound, even for a constant checkout.

## Cooperative tariffs across modules

[Rates](public/cooperative/Rates.cod) calls both the individual and
combined rates. [Local](public/cooperative/Local.cod) prints 330 and
490 through the ordinary exported functions. Exchanging their declaration
order must preserve both results.

[Quote](public/cooperative/Quote.cod) needs 100, 130, 230 and 260 under
[Calls § C3 for type-qualified calls](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#c3-for-type-qualified-calls).
The two combined tariffs use the same methods with different successors.
Calling only Handling and Peak inside Rates must never cause the importer
to print 130 and 200 for the combined tariffs.

[Failure](public/cooperative/Failure.cod) starts at Handling, then tries
HolidayParcel. Its second charge must reach the failing Peak operation
and leave 130 intact. Exchange the order of the two exported helpers in
[Chain](public/cooperative/Chain.cod) to change which activation owns the
ordinary entry. The first charge still succeeds and the second departs.

Remove either or both helpers from each provider. Quote and Failure
must still give the same results. The compiler prepares complete public
chains even when the provider has no local call.

A public start cannot borrow a private successor.
Make only Peak's implementation private in Rates. Handling alone still
gives 130, the local wrappers still give 330 and 490, and the imported
HolidayParcel demand must stay located. A private function returning
the fee of 30 inside the public Handling method is fine.

Run the local Tariff and ChainDeparture alongside these checks. The
[continuation checks](continuations.sh) also run the two orders through
the imported record and a generic bound. From the repository root run

```sh
workloads/level-2/type-qualified/continuations.sh build/bin/cod-booter
workloads/level-2/type-qualified/continuations.sh build/checked/bin/cod-booter
```

The script changes only temporary copies of the providers and adapters.
With Handling followed by Peak, both local aliases give 230. Reversing
those inputs gives 260. One command imports the clients in both orders,
keeping each receiving module's view of the same Parcel. Calling
`T::minimum() + T::minimum()` doubles each charge, including the original
noncooperative prices of 130 and 200. In the failing variant, a bounds
failure in Peak prevents evaluation of a later division by zero. Moving
the division first instead reports the division in Checkout. The caught
path keeps 41 in the destination, adds 10 in the handler and adds 1
during cleanup.

[Services](public/cooperative/Services.cod) exports a common Tariff
requirement. Neither Handling nor HandlingOnly has a successor on its
own. [SendParcel](public/cooperative/SendParcel.cod) prints 130 because
Parcel supplies BaseRate after Handling. Merely selecting the other
types adds no demand. [NoBase](public/cooperative/NoBase.cod) must
report a missing successor at minimum and identify Surcharge as
Services.cod::Handling. Change the selection to HandlingOnly under
the same alias and expect the same error with that starting type.

Removing Parcel from Services leaves Handling with no concrete
successor in that module. The provider still checks its body. A client
that only imports Handling prints 41 and a separate BaseRate call gives
100. Demanding Handling reports the missing successor at the call. An
importing record that adds BaseRate after Handling supplies the missing
continuation and gives 130.

The booter supports these foreign chains for public niladic UInt64
functions without incoming symbol requirements. A provider offers
one additional entry per eligible cooperative method. A receiving
module supplies its checked successor through local functions for the
demanded order. The temporary step table is bounded by the size of
the composed orders. An unproved private step or an order exceeding
that space stops at the use.

## A numerical exit during a protected assignment

Run `bash workloads/level-2/type-qualified/arithmetic-defer.sh build/checked/bin/cod-booter`
from the repository root. The [driver](arithmetic-defer.sh) keeps the
addition in Handling and checks both the selected provider and a receiving
Parcel order. Compare an imported amount that adds 30 to fee with adding
30 in the caller. The checks include declaration checking, C provider
generation and hosting. See [v0.4.0 deferred registration and execution](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/ResultsAndCleanup.md#deferred-registration-and-execution).

| Fee | Block defer trace | Nested trace | Finally trace |
| --- | --- | --- | --- |
| 200 | 1 231 | 4 1 3 231 | 1 231 |
| Index out of bounds | 1 2 52 | 4 1 3 2 52 | 2 1 52 |
| UInt64 maximum | 1 | 4 1 3 | 1 |

The forwarder prints 4 at exit. The caller drains its blocks in reverse
registration order, printing 1 then 3. Only the handler prints 2. It adds
10 to the retained 41, and cleanup contributes one. Overflow exits with
status 70 and identifies the original plus in the file doing the addition.

### Saving an invocation before the assignment

The driver registers `defer log(take(tag))` with tag 8, changes tag to 9,
then registers the block. Preparation prints 7 once. At exit the block
prints 1 before log prints the saved 8. The same traces apply to
Packed and HolidayParcel, an imported amount and the caller's own addition.

| Fee | Saved call and block | Two calls after the block | Saved call in forwarder too |
| --- | --- | --- | --- |
| 200 | 7 1 8 231 | 7 9 8 1 231 | 7 4 1 8 231 |
| Index out of bounds | 7 1 8 2 52 | 7 9 8 1 2 52 | 7 4 1 8 2 52 |
| UInt64 maximum | 7 1 8 | 7 9 8 1 | 7 4 1 8 |

If take fails after printing 7, only the earlier log(6) and block run.
The trace is `7 6 1 2 52`. If amount fails before take starts, only log(6)
has registered. A bounds failure gives `6 2 51` and overflow prints just 6.

A failure inside log reaches the deferred failure queue. A handler for
UnhandledDeferError observes the assigned 230 on success or the original
41 on a bounds failure. With the handler and cleanup increments the
results are 241 and 52. Overflow still exits at the original addition.

The booter checks every active registration on the numeric exit path.
This covers fixed blocks that can finish normally and fixed saved calls
with a checked invocation and failure queue. The repeated registration
and deferred catch controls still diagnose code 21 at the affected call.
