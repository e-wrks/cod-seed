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
python3 -B workloads/level-2/declaration-identities/origins.py build/bin/cod-booter
python3 -B workloads/level-2/declaration-identities/origins.py build/checked/bin/cod-booter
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

[Method identities in error reports](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Modules.md#method-identities-in-error-reports)
govern [origins.py](origins.py). The error stays on the offending argument
or label. The note names the call as written, the original family and its
UUID. These calls have failed argument matching, so the identified entity
is the family. Unknown names have no UUID.

Removing the second overload from [Offer.cod](Offer.cod) leaves both tier
calls in [Checkout.cod](Checkout.cod) invalid. The qualified name and
the alias must each report the same family in either order. With a budget
of one the first error retains its note. Outstanding checks give status
8. The runner also checks object and bitcode commands and verifies that
all rejected commands leave the output directory empty.

The freight control uses one local prerequisite on the same type
parameter per head, and one operation call in the generic helper with
up to two explicit unary constraints. The trusted translator needs the
referenced head declared first. The checked demand occurs when the
helper is instantiated. A missing implementation for a mandatory
prerequisite already fails in the declaring module, even with no client
call. The tests also cover circular requirements, both constraint orders,
two successive prerequisite edges and an independent later error.

Selection permissions, method eligibility and interpretation are separate
from declaration identity. Loose sources retain local graph references.
The compiler never calls the public random generator to identify a declaration.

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

## Rebuild the same parcel module

[CoD v0.8.3 Modules](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Modules.md#stable-uuid-derivation)
specifies the package, defining filename, declaring scope and method keys.
[The parcel example](https://github.com/e-wrks/cod-lang/blob/v0.8.3/design/ModuleWorlds.md#rebuilding-the-parcel-module)
gives eight stable-branch reference UUIDs and a legacy package key. The caller supplies both
`--project-git-url https://example.org/store` and
`--project-stable-branch stable`. The resolved file is `shipping.cod`.
The driver does not contact the repository.

Run after the selfcheck above, in the same writable build tree on Linux.
The observer relinks the regular objects with a linker wrapper and builds
a separate translation observer from the trusted source. It records the
actual input frames and the unmodified digest. The regular commands
perform the user-visible checks, translations, links and runs.

```sh
cases=workloads/level-2/declaration-identities
make -f "$cases/observe.mk" build/identity/bin/first build/identity/bin/second build/identity/bin/trusted
for driver in build/bin/cod-seed build/bin/cod-booter build/checked/bin/cod-booter
do
    python3 -B "$cases/stable.py" "$driver"
    python3 -B "$cases/rows.py" "$driver"
done
python3 -B "$cases/layout.py" build/bin/cod-seed build/bin/cod-booter build/checked/bin/cod-booter
```

[stable.py](stable.py) checks every observed digest and compares the
published examples plus the tier overload and two concrete comparison
methods. It moves the checkout, changes the branch, moves and renames the
declaration, and restores the old key. It also reverses declaration order,
changes a body and owner spelling, removes the tier and selects through
a renamed façade. Separate ordinary calls give 41, 17/23/23 and 12.
The observer sees which keys were hashed. It cannot tell which declaration
a binding selected or what made that selection available in the caller’s
module world. Read the client results and the diagnostics separately.
Loose compilation must not claim the project keys.

The checked cases additionally cover constructors, two cap members named
`@fee`, conflicting bare names, and failed generic demands from a different
module. The latter identify the spelling in the helper, the defining
family and its complete UUID. Each rejection runs in all three modes
with no provider output. These tests exercise free nominal value and
required readonly reference parameters, and unary nominal head
implementations. They do not establish interchange for arbitrary
structural patterns, receiver methods or independently built interfaces.

## Open a saved Desk

[ParcelLayout.cod](ParcelLayout.cod) publishes one reference to a
16-byte Parcel. Loading it and reading mass gives 12. A mismatched
image reaches the type assertion handler and gives 92.
[Regions § Layout checksums](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Regions.md#layout-checksums)
requires layout evidence independently of both the type UUID and the
file checksum. [layout.py](layout.py) checks the two published
`example-u64-le-v1` vectors as a reference. The regular DBMR profile
`cod-dbmr-graph-v1` frames the target-specific descriptor as a single
field. It includes the pointer width, root and ordered reachable shape
table with local back references. The compiler appends the full 32-byte
digest. Opening compares the entire expected metadata before typed use.
The older unchecked schemas are incompatible.

At both regional widths the test compares complete files across drivers,
moves the file to another checkout and inserts an unrelated declaration.
Swapping mass and volume leaves the Parcel UUID and size intact but
changes the dependent layout. Reopening fails in either direction.
The test also changes the branch or nominal identity, removes or changes
the digest, supplies an unknown profile with its own digest, and alters
a field while keeping the expected digest. It recomputes the outer
checksum for each metadata change. A separate edit damages only the
payload. Restoring the original file restores the result.

## Copy from a named row

[CoD v0.8.3 defining keys](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Modules.md#stable-uuid-derivation)
and [indexed destinations](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/libraries/Collections.md#bounds-and-indexed-destinations)
govern [rows.py](rows.py). Run the commands above on Linux. The caller
writes `rows[0] <- prior` through a direct selection and a renamed
re-export. Both must copy **41**. A second definition in `Twin.cod` with
the very same text must fail. Repeat with loose inputs and a supplied
package. The two booters check refusals and run all five commands. Link
the emitted object and bitcode separately, and compare trusted bitcode
for the positive inputs.

The destination coordinate runs first. Growth there and a write to the
source give **71 59**. An out-of-range coordinate gives **71 81 17**,
skipping the initializer that would have printed 78. A saved source
evaluates its own index once, printing **72** before the destination
prints **71**. Changing the source after the copy leaves **41 73**.
The [movement observer](../../level-3/fixity-expressions/observe_move.c)
checks one large move on each booter link of the moving cases. The seed
produces the same values without a move in these cases.
