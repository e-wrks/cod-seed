# One comparison through two module paths

[CoD v0.7.0 Modules, declaration identities](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/Modules.md#declaration-identities)
and [Calls, sharing an operation](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/Calls.md#sharing-an-operation-by-using)
govern these callers. Build from the repository root with the normal SDK and
a writable build directory.

```sh
ulimit -s 65536
./build.sh selfcheck
cmp build/first/cod_providers.c build/second/cod_providers.c
cmp build/first/cod_providers.h build/second/cod_providers.h
python3 -B workloads/level-2/declaration-identities/check.py build/bin/cod-booter seed
python3 -B workloads/level-2/declaration-identities/check.py build/checked/bin/cod-booter
```

* [Weight.cod](Weight.cod) orders the same parcels as its definition even
  when the caller selects volume. The test repeats the call with the
  qualified name and with only the head selected. Reversing the definitions
  cannot turn weight into volume. Selecting both as one short name is an error.
* [Freight.cod](Freight.cod) declares a surcharge. Its explicit
  `using ByWeight[T]::cmp` makes `FreightOrder::cmp` another path to
  `ByWeight::cmp`. Both paths retain the same family UUID through a
  relay and renaming. The independent declaration `ByVolume::cmp` has
  its own UUID. The test covers one earlier unary head with its parameter
  passed unchanged. A different argument, missing evidence or a new body for
  the shared requirement must fail.
* [Charge.cod](Charge.cod) asks for the parcel's mass. Following
  [Calls, head prerequisites and implementation environments](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/Calls.md#head-prerequisites-and-implementation-environments),
  the test adds `weigh` to ByWeight and uses volume for the surcharge.
  With only that reference, `charge(a)` lacks proof for
  `ByWeight::weigh`. Adding `∀[ByWeight[T]]` to FreightOrder's head
  or requiring both heads on the helper gives 12 then 3. Only the
  explicit operation reference introduces `FreightOrder::cmp`.
  Neither route introduces `FreightOrder::weigh`.
* [client.cod](client.cod) selects the same type and rate directly and
  through [desk.cod](desk.cod). [Member.cod](Member.cod) repeats a type
  application through two paths. Replacing its family with an identically
  written independent declaration or changing only its argument breaks the call.

Each booter checks declarations, emits providers and hosts the commands.
Rejections must leave the provider directory empty. The optional `seed`
argument also translates and links supported valid inputs with the trusted
translator. Only the booters check invalid programs.

The freight control uses one local prerequisite on the same type
parameter per head, and one operation call in the generic helper with
up to two explicit unary constraints. The trusted translator needs the
referenced head declared first. The checked demand occurs when the
helper is instantiated. A missing implementation for a mandatory
prerequisite already fails in the declaring module, even with no client
call. The tests also cover circular requirements, both constraint orders,
two successive prerequisite edges and an independent later error.

Declaration UUIDs identify definitions inside the resolved source graph.
The compiler keeps selection permissions and interpretation separately.
The tests exercise the observable bindings. They assume no equality of
private compiler IDs between independent builds or edited source graphs.
Durable region tags have their own compatibility checks. The compiler
does not use the public random generator to assign declaration IDs.

## Checkout with an optional service tier

[Offer.cod](Offer.cod) and [Checkout.cod](Checkout.cod) are the two
[v0.7.0 checkout blocks](https://github.com/e-wrks/cod-lang/blob/v0.7.0/design/ModuleWorlds.md#one-required-quote-and-two-callable-overloads).
The replay saves the offer as `prices.cod`. It also runs a checkout that
prints each value before the assertions. Under
[Calls § Required overloads of a shared family](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/Calls.md#required-overloads-of-a-shared-family),
`export using proc quote(item:const T in O) -> UInt64 ∀[const owner O]`
requires a unary operation. The existing function supplies that operation.
The concrete desk still offers the tier method through both the qualifier
and the selected alias. Expect 17, 23 and 23.

* Removing the tier leaves the three unary calls at 17. Each of the two
  original tier calls then fails. Removing the unary method instead makes
  the empty implementation fail on import.
* Asking for tier 6 in checkout requires a second signature. With both
  signatures all three answers are 23. The separate Boolean tier overload
  gives 33 for a concrete call. The generic checkout cannot rely on it.
* When only the tier procedure reads `@fee`, the unary client also needs
  that supply. With four installed the full checkout gives 17, 27 and 27.

## Names in diagnostics

[WeightAlias.cod](WeightAlias.cod) uses a misleading alias in the caller.
[Fees.cod](Fees.cod) and [Bill.cod](Bill.cod) put the use in a separate
[helper](https://github.com/e-wrks/cod-lang/blob/6fee1b0cd11fc57b301da7a4af62461ef29bd688/design/ModuleWorlds.md#identifying-a-method-in-an-error).
The [post-release diagnostic contract](https://github.com/e-wrks/cod-lang/blob/6fee1b0cd11fc57b301da7a4af62461ef29bd688/spec/Modules.md#method-identities-in-error-reports)
puts the failed demand at the bill and identifies the helper's use at
`fees.cod:3:12`. The original declaration is
`shipping.cod::ByVolume::weigh`. No method has been chosen. The suite
compares the family UUIDs of three failed demands in a single graph.
Selecting ByWeight instead yields 12. Adding the ByVolume prerequisite
to the helper yields 3.
