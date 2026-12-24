# Argument sending, entry and active bindings

[CheckMode](../workloads/level-2/argument-defaults/CheckMode.cod) installs
1 for `@mode`. A relay installs 2 and calls a method with a defaulted
parameter. The method combines the parameter and the mode at entry.

| Source of the default | Ordinary returned call | Explicit tail transfer |
| --- | --- | --- |
| Caller context, `{{ return @mode }}` | 22 | 21 |
| Definition context, `{ @mode }` | 22 | 11 |

[CoD v0.7.1 defaults](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#argument-binding-and-defaults) ·
[Incoming bindings](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#incoming-bindings-and-checked-departures) ·
[Callable storage](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#callable-selection-and-storage) ·
[Direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#direct-lexical-access)

## Two programs connected by parameter identity

Maintain separate sending and receiving representations. One combined
pass would have to model two environments and an interval that can contain
cleanup, cancellation, relocation and changes of binding. Share their
established facts across checking, completion analysis and lowering.

* Publish parameter identities, types, labels and initializer origins from
  the declaration. [Select](Selection.md) with the default metadata. Inspect
  the expression only for a selected use. An explicit null supplies a value.
  A bare `-> name` requests a default. An error in the winning default must
  not trigger another search.
* At the call, retain written order independently of parameter position.
  Prepare the callee and receiver before later operands can replace them.
  Evaluate reached operands once in source order, then caller-context
  defaults in parameter order. Their ordinary free locals belong to this
  caller. Symbol references keep their defining identities. Preserve bits
  values, [selected loans](OwnerRelativeReferences.md) and the custody of
  transferred inputs until entry or cancellation. An ordinary bits parameter
  has independent callee storage (H-272). An external-owner pointer can
  forward a nullable selection without reading its target (H-317).
* At entry, initialize slots in declaration order, evaluating definition
  defaults there with access to already initialized inputs. A plain
  deferred call sends at registration. An [explicit transfer](Results.md)
  sends before leaving and receives under the surviving bindings. Failure
  skips remaining work in that phase. Release each abandoned resource once
  and route the failure to the handlers active in that phase.

Apply [the managed reference rule](OwnerRelativeReferences.md#no-early-address-preparation)
to both sides of every call, including implicit calls. Preserve the
[owner, offset and physical layout](OwnerRelativeReferences.md#layout-belongs-to-the-selected-target)
through entry and further calls. Check that the formal can access the
selected storage at its actual width. A definition default or
the body can move the backing before the first read. Only the immediate
access may resolve the address. A deferred call saves the selection at
registration. A deferred block that reads a live binding selects it at exit.

### Readonly arguments from indexed rows

In [the original compiler caller](https://github.com/e-wrks/cod-seed/blob/98fe8556a2c42d806468c7998dfc6b658b8fc26c/booter/cod/semantics/OperandChecking.cod#L37647-L37660),
`matches_identity_field(cases[site], nullable)` lends one whole sum to
`field:const ConstructorCaseFact in C`. The caller has checked that the
site exists. [Matching in place](https://github.com/e-wrks/cod-seed/blob/58c07e07393080b62a9446488b2faebd4cc6ba49/booter/cod/semantics/OperandChecking.cod#L37647-L37656)
let bootstrap proceed at that revision. The ordinary call exercises
the full loan path.

**Adopted for the seed, booter and planned production compiler.**
Share operand checking and
[reference reception](OwnerRelativeReferences.md#retaining-an-indexed-row)
for readonly loans of inline sums and products and of
[targets selected through reference slots](#readonly-arguments-from-reference-arrays).
Apply CoD v0.8.3
[indexed read](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/libraries/Collections.md#indexed-storage-and-traversal),
[argument order](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Calls.md#argument-binding-and-defaults)
and [loan forwarding](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#binding-access-and-placement).

* Take the required reception from the [selected formal](ModuleWorlds.md#inputs-to-semantic-checks).
  Preserve an authored indexing operation. For a builtin indexed read,
  pass only the checked demand for element kind and access from the
  signature to aggregate loan preparation. Exclude declaration origin.
* In the booter, identify the argument consuming the checked indexed loan.
  Reuse `IndexedAggregateLoan` and `check_indexed_aggregate_element` for
  inline rows and `check_reference_array_index` for reference elements.
  Preserve the array member, [index domain](ArrayIteration.md#index-types-and-element-representation),
  presence and readiness checks. Apply the same ordinary argument
  checks for access, lifetime and actual owner. Compare nominal
  types by [type UUID](ModuleWorlds.md#no-module-identity). Check layout
  compatibility separately. A bits element can supply either a loan or
  an independent value according to the selected parameter.
* Prepare the array and coordinate once in written order. Check bounds
  before the next argument. On failure skip the remaining arguments and
  entry, preserving ordinary cleanup. On success forward the selected
  target even if a later argument rebinds the array or changes the index.

**Acceptance.** In `read(rows[coord()], later())`, let `coord` print 71
and select row 1 holding 41. Let the second argument print 73, grow the
same backing and write 59 to row 1. Both row kinds must give **71 73 59**.
A saved copy would give 41. Replacing the sum with an empty alternative
read as zero gives **71 73 0**. Rebinding the array alone leaves **71 73 41**.
An invalid coordinate caught by a handler printing 81 gives **71 81**.
Keep the same outcomes when the reader is selected by re-export. Verify
the original two-argument helper call through compiler selfcheck.

**Earlier failure.** At [6c8cffd](https://github.com/e-wrks/cod-seed/commit/6c8cffd9e00a5a7ca128e8c5422f73649495ea55)
both booters skipped [indexed loan preparation](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/booter/cod/semantics/CaseSchemas.cod#L3634-L3692)
for the readonly sum beside its caller and reported code 43 at the bracket.
Moving only the reader to a separate file reached the [existing helper](https://github.com/e-wrks/cod-seed/blob/6c8cffd9e00a5a7ca128e8c5422f73649495ea55/booter/cod/semantics/CaseSchemas.cod#L597-L620).
That caller passed with small storage and failed after movement. Repair
the accepted call and the missing check together.

[The booter](../booter/cod/semantics/OperandChecking.cod) now uses
the ordinary guarded call in the compiler itself. The selected parameter
and its [row access convention](OwnerRelativeReferences.md#retaining-an-indexed-row)
determine what the caller must prepare. The
[workload](../workloads/level-2/sum-arguments/README.md#readonly-indexed-arguments)
separates selecting an element from reading its value.

### Readonly arguments from reference arrays

`read(entries[1], 0:UInt64)` lends the selected `Entry` directly to
`r:const Entry in A`. The caller needs no intermediate binding.
Start with the [saved entry example](OwnerRelativeReferences.md#inline-elements-and-reference-slots).
Put `export data Entry { n:UInt64 }` in `Types.cod` with `default UInt64`.
Replace the local type declaration with `using "./Types.cod" Entry;`
and add these declarations beside `demo`.

```cod
func read(r:const Entry in A, after:UInt64) -> UInt64 forall[const owner A] {
    return r.n
}
proc coord() -> UInt64 { behave @print(71:UInt64); return 1:UInt64 }
```

Keep the construction of `entries` and replace the rest of the body with
the following call and a fresh indexed read.

```cod
behave @print(read(entries[coord()], {
    behave @print(73:UInt64)
    entries[1] = other;
    const ref more = make Growth(1048576:UInt64, 7:UInt8) in g
    assert more[1048575:UInt64] == 7:UInt8;
    item.n <- 23;
    0:UInt64
}))
behave @print(entries[1].n)
```

Expect **71 73 23 41**. The [first argument](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Calls.md#argument-binding-and-defaults)
selects `item` once. A payload copy would give 17. Reading the slot
again at entry would give 41. The [selected target](OwnerRelativeReferences.md#receiving-a-reference-array-element)
survives movement and sees the write of 23.

* For the inline control use `Entries[val Entry, UInt64]` filled with
  `make Entry { n <- 17:UInt64 }`. Replace the rebind with
  `entries[1] <- make Entry { n <- 41:UInt64 }`. The loan sees the
  change to the row itself, giving **71 73 41 41**.
* If `coord` returns 2, catch `IndexOutOfBoundsError` around the call and
  print 81. Expect **71 81 17** with the second argument and entry skipped.

**Adopted.** Use the [same operand check](#readonly-arguments-from-indexed-rows)
for declarations, C provider generation, bitcode, object and hosted
execution. The checked indexed read must identify the argument receiving
the loan, whether the reader is local, imported or re-exported. Retain
the selected formal's readonly access and any [shared owner requirement](#reference-arguments-with-a-shared-owner).
The loan grants no permission to rebind the slot.

**Coverage at [4b2cc69](https://github.com/e-wrks/cod-seed/commit/4b2cc69eb96580f0ef63fd087d84bec8eeec479d).**
Export `read` from `Read.cod` with the same import and default, preserving
the [defining key](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Modules.md#stable-uuid-derivation)
of `Entry`. The first booter's commands disagreed even on the constant
index call. The inline control passed in all five commands.

| Reader | Declarations and C provider | Bitcode, object and hosted run |
| --- | --- | --- |
| Beside the caller | Accepted | Unproved owner (code 5) |
| Imported directly or by re-export | Unproved owner (code 5) | Accepted, moving example printed 71 73 23 41 |

The [reference index](https://github.com/e-wrks/cod-seed/blob/4b2cc69eb96580f0ef63fd087d84bec8eeec479d/booter/cod/semantics/OperandChecking.cod#L24813-L24832)
already records the owner, target type and selection. The [local check](https://github.com/e-wrks/cod-seed/blob/4b2cc69eb96580f0ef63fd087d84bec8eeec479d/booter/cod/semantics/OperandChecking.cod#L8152-L8156)
can identify which argument borrows an inline row. A [signature check](https://github.com/e-wrks/cod-seed/blob/4b2cc69eb96580f0ef63fd087d84bec8eeec479d/booter/cod/semantics/OperandChecking.cod#L8243-L8269)
can admit the local call during declaration checking. The [imported check](https://github.com/e-wrks/cod-seed/blob/4b2cc69eb96580f0ef63fd087d84bec8eeec479d/booter/cod/semantics/OperandChecking.cod#L14896-L14912)
requires the [link to the argument](https://github.com/e-wrks/cod-seed/blob/4b2cc69eb96580f0ef63fd087d84bec8eeec479d/booter/cod/semantics/OperandChecking.cod#L14107-L14112)
in that mode. Preserve this link for reference elements through checking
and receipt. Continue to reject incompatible types and owners in every
command. Uniform support remains open.

### Reference arguments with a shared owner

In [the two-input reader](../workloads/level-2/sum-arguments/indexed.py),
`read(x:const Row in A, y:const Row in A)` combines the two payloads
as `100 * a + b`. The fixed sum `held` contains 19 and `rows[1]` contains
41. Both belong to the same lexical activation. Expect **1941** from
`read(held, rows[1])` and **4119** from the reverse, including through
a relay that receives `held` and the whole array under A.

**Adopted for the seed and booter.** Keep one checked binding for A
and [a storage selection for each target](OwnerRelativeReferences.md#storage-access-for-each-borrowed-target).
Apply CoD v0.8.3 [owner equality](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Calls.md#specificity-of-input-owner-equalities)
to every argument mapped to A. Require proof that all share A. Splitting
A into two parameters would weaken that requirement. Preserve each loan's
[access and lifetime](https://github.com/e-wrks/cod-lang/blob/v0.8.3/spec/Storage.md#binding-access-and-placement).

At [90051b5](https://github.com/e-wrks/cod-seed/blob/90051b53b2e0542985bf98d70d9c22961bb97ef7/booter/cod/semantics/OperandChecking.cod#L6022-L6037)
one storage choice per role rejected the mixed call. Forwarding the fixed
input from the relay bypassed that check. The second read then used the
first target's storage convention and failed in either order, even without
growth. Requiring a fixed sum whenever another input carries A would also
lose valid indexed calls to that same definition.

**Acceptance.** Use one signature for both mixed orders, two fixed sums
(19 and 23) and two indexed rows (17 and 41). The
[workload](../workloads/level-2/sum-arguments/README.md#readonly-indexed-arguments)
expects **1941 4119 1923 1741**. With a third loan of a scalar under A,
adding its value of 1 gives **1942 4120 1924 1742**.

Repeat the [argument order check](#readonly-arguments-from-indexed-rows)
with both loans. The coordinate prints 71. The last argument prints 73,
grows storage and writes 29 to the fixed target and 59 to the row.
Expect **71 73 2959** or **71 73 5929**.
A bounds failure gives **71 81**, skipping that argument and entry.

### Entering with a region and a supplied body

[CommitNotice](../workloads/level-2/loan-forwarding/CommitNotice.cod)
passes the whole Batch to deliver. The caller keeps count in its own
activation. The supplier accesses count while deliver owns the batch.
The ordinary call and a non-tail `HereLaunch` use the same checked
consumption link. Clear the holder's cleanup flag only after preparing
the arguments and descriptor successfully, just before entry. Tail
transfer keeps its existing pending controller.

The [entry checks](../workloads/level-2/loan-forwarding/entry.py)
observe the release before the caller prints count. Borrowing the two
recipients delays release until after that print. A failed last argument
leaves release to the caller. A failure in send or afterwards leaves
release to deliver. All three propagate the original bounds failure.
The trusted seed still declines the owning parameter with a supplied
body. See CoD v0.7.2 [Payload transfer and place selection](https://github.com/e-wrks/cod-lang/blob/v0.7.2/spec/Storage.md#payload-transfer-and-place-selection)
and [Direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.7.2/spec/Calls.md#direct-lexical-access).

## What an invocation retains

A function value retains selected code. A functor value also fixes a
receiver, its owner and access. Rebinding the source slot cannot redirect
that selection. Mutating the chosen receiver can change what the call
reads. H-563 keeps the holders lexical, even inside a compound value.
A backed field instead holds a same-owner receiver edge with the information
to form a new lexical view. [Stored selections](StoredGraphs.md) need a
decodable identity. A procedure with no effects still cannot fill a
function-only slot.

A stateless [owned callable](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#owned-callables) has two
entry paths. A direct call needs no receiver allocation. A use requiring
a receiver needs one established owner and the ordinary singleton checks.
Keep that choice separate from selecting a function value. For a parameter
typed from a family, check the [whole promised family](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/CallableViewsAndCaptures.md#runtime-callable-contract)
even when the current caller exercises only one method.

A synchronous `here` callback accesses [live slots](#stored-selections-and-live-slots)
of its particular supplying activation. Preserve its lexical control
destinations when forwarding. Check zero, one and repeated invocations
against possible updates, including rebinding, consumed owners and
invalidated refinements.
Prevent escape beyond the supplying activation. A callable type can itself
retain a dependency through a default, even if the selected code reads
no local. See [stored values and live slots](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/CallableStorageAndHereAccess.md#where-stored-values-differ-from-live-slots).

### Control destinations in a here callback

Watch whether `invoke` adds one and whether `demo` reaches 91.

```cod
using symbol "std:io" @print
proc invoke(here body() -> UInt64) -> UInt64 { return body() + 1:UInt64 }
proc demo() -> UInt64 {
    try {
        val n <- invoke() { continue 41:UInt64 }
        behave @print(n)
    } finally { behave @print(78:UInt64) };
    return 91:UInt64
}
behave @print(demo());
```

| Single-brace body | Checked destination | Output |
| --- | --- | --- |
| `continue 41:UInt64` | Feedback to `body()` | 42 78 91 |
| `break 41:UInt64` | Completion of the originating `invoke` call | 41 78 91 |
| `return 41:UInt64` | Return from the supplying `demo` | 78 41 |

**Dispatch by the checked target.** A loop or case inside the callback
has its own [local destinations](Cleanup.md#local-transfers-in-callbacks-and-deferred-blocks).
For example, `case true of { _ -> { break 41:UInt64 }; _ -> { 51:UInt64 } }`
completes the case with 41. The addition still runs, giving **42 78 91**.
Keep [callback feedback and call completion](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/object/ModuleLowering.cod#L14087-L14124)
separate from [supplier return](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/object/ModuleLowering.cod#L13336-L13350).
Preserve these destinations through synchronous forwarding. A double-braced
callback owns its return. Escaping failures follow the existing
[call boundaries](Results.md#control-edges-that-survive-a-call).

The trusted seed and both f98c058 booters agree on the three table rows.
With the local value break, both booters stop during emission with
completion code 15. The seed lacks value breaks in cases.
See CoD v0.8.2 [direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#direct-lexical-access)
and [case control](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Source.md#case-heads-and-control).

### Control targets in loop bodies

In the [deferred loop](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/workloads/level-2/installation-scopes/deferred.py#L38-L39),
removing the parentheses around `0 .. 2` must preserve **73 95** for
`break` and **73 95 95** for `continue`. An ordinary name in the
enclosing scope makes a missed transfer observable even when checking
succeeds.

```cod
default UInt64
using symbol "std:io" @print
proc demo() -> void {
    val break <- 77:UInt64
    for (i in 0 .. 2) { behave @print(i); break; behave @print(81:UInt64) };
    behave @print(91:UInt64)
}
demo();
```

Expect **0 91**. Change both occurrences of `break` to `continue` for
**0 1 91**. The seed and both f98c058 booters print **0 81 1 81 91**
in both cases. Removing the local leaves an unbound name. Grouping the
whole range gives the expected traces.

**Use the existing body control context for every loop in both compilers.**
Keep the compact two-bound representation and [coordinate check](ArrayIteration.md).
Evaluate [range bounds](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#range-and-slice-values)
once in written order before introducing the index. Enable transfer
parsing for the body as for `while`. Give the body its checked loop
target regardless of how the header stores its bounds. Keep the index
and that target out of the zero-visit `else`. Preserve ordinary uses
of the same names outside transfer contexts.

At f98c058 the [parser](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/syntax/ExpressionParser.cod#L1421-L1456)
tests whether the header reused the source row. Inside a case, transfer
parsing is already enabled but [resolution](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/semantics/NameResolution.cod#L4807-L4828)
still clears the compact loop's target. The seed makes the same two
choices in [parsing](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/seed/lang_syntax.hh#L3198-L3215)
and [scope validation](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/seed/lang_syntax.hh#L4104-L4111).

Resolve each transfer once using the enclosing [case](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Source.md#case-heads-and-control),
loop, callable or [supplied body](#control-destinations-in-a-here-callback).
Ordinary loops take bare transfers. Keep the producer's declared
[feedback contract](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#completion-and-feedback)
for a generator. A nested loop takes its own transfers. Preserve the
boundaries of full scopes and deferred blocks. Use the same destinations
for [completion and cleanup](Cleanup.md#advancing-and-exiting-a-loop)
and [effect supply](#effect-supply-on-loop-edges).

**Bootstrap implementation.** Both parsers enter transfer context when
they enter the body. The booter binds the body target before resolving
the statements. The seed uses the loop's body index for either header.
The [loop controls](../workloads/level-2/booter-cli/conditional-loop/README.md)
pair the two spellings, exercise an outer name and count calls to both
bounds. The generator example checks that a bare break inside an inner
range leaves the outer feedback destination intact.

## Dynamic requirements

Keep symbol identity, family publication and active installation separate.
Resolve a cap by its nominal identity. Preserve the promised invocation,
admitted operations, incoming ceiling and checked departures independently.
Including particular symbols cannot silently inherit a parent's operations.

Before 2.0, subtract definitely installed symbols at each use, then union
the remaining requirements across the entire visible family in its selected
interpretation. Include cleanup and calls made on behalf of the operation.
An audited inventory method can make `@audit` necessary even at a known
dictionary call. The [family-wide rule](https://github.com/e-wrks/cod-lang/blob/v0.8.2/design/SymbolicDynamicScope.md#family-wide-effect-requirements-before-20)
avoids predicting dispatch. Revisit that trade-off if a caller pays a
recurring supply cost. Within a method, check which paths reach each use.

Prepare an installation while the old bindings are visible. For a
[symbolic procedure](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#symbolic-storage-categories), snapshot
the required bindings when activating the definition. `perform` overlays
the captured set. `behave` uses the current bindings. A reference symbol
retains the owner selected when installed (H-482, H-561). Shadowing the
owner symbol later cannot redirect it. A [whole-region installation](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/GraphGrainedMemoryManagement.md#dynamic-resource-ownership-and-temporary-shadowing)
consumes the named owner. Preserve hidden resources during shadowing
and prevent extraction from the active binding. Restore previous bindings
on every departure. Ordinary writes through those bindings survive
restoration. [Entry defaults](ModuleWorlds.md#startup-has-its-own-dependencies)
are a separate startup decision.

### Effect supply at joins

A report installs its units before making an optional tax adjustment.
Both calls below must print 73 without asking the caller for `@units`.

```cod
default UInt64
using symbol "std:io" @print
val symbol @units:UInt64;
val symbol @tax:UInt64;
proc demo(flag:bool) -> void {
    effect @units <- 73:UInt64;
    if (flag) { effect @tax <- 3:UInt64 };
    behave @print(@units)
}
demo(false);
demo(true);
```

**Decide supply independently for each canonical symbol at each use.**
Replacing the adjustment with an installation of 78 for `@units` gives
**73 78**. With no initial 73, that version needs an incoming binding on
the false path. An else arm installing 82 or returning from the procedure
removes that need. Apply the same check to a helper call that requires
`@units`. See [CoD v0.8.2 incoming bindings](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#incoming-bindings-and-checked-departures).

Keep the direct prefix lookup where it proves supply. When installation
chains diverge, reuse [the booter's symbol check](../booter/cod/semantics/SymbolicBindingChecking.cod)
for the current identity and kind. Carry `ScalarSupply` over the bound
sequence and [checked control flow](../booter/cod/semantics/CompletionChecking.cod).
Use `merge_supply` at each destination. Ignore `Unreached` arrivals.
One `Unsupplied` arrival defeats the proof. All reachable arrivals must
be `Supplied` to discharge a reached use. Record the answer in `SymbolUses`
before propagating family requirements. This needs no second flow graph
or search from entry for each read.

* An installation adds a proof only for its own symbol and only after
  it succeeds. Carry the proofs for other symbols through unchanged.
* Start each `if` arm from the completed test. Include the path through
  an omitted else and account for short-circuit evaluation. In a `case`,
  a miss, declined guard or `fallthrough` resumes the scan. Join normal
  arms, case breaks and any unmatched path that can complete the case.
* In a `try`, feed the [selected catch](Cleanup.md#route-the-failure-without-losing-the-original)
  from the failure site. An installation whose operand throws leaves the
  earlier binding in force within its scope. Check `finally` on every
  arrival, including a pending return. Join only the body and catch paths
  that continue after cleanup for the following use.
* Publish supply at the [checked destination](../booter/cod/semantics/CompletionChecking.cod)
  after intervening cleanup. For example, in a single-brace case arm containing
  `try { fallthrough } finally { effect @units <- 78:UInt64 }`, the next
  wildcard arm can read 78. A departure replacing the scan follows its
  own destination. Use these same edges for direct reads, helper calls
  and [pending actions](Cleanup.md#pending-actions-across-control-transfers).
* Restore the previous bindings on full-scope exit. Respect the existing
  [installation scope](#installation-scope), argument preparation,
  [deferred execution](#effect-supply-for-defer)
  and [replay](#dynamic-symbol-replay) points.

The join proves [availability](#binding-availability-and-activation).
Restoring the incoming installation chain at every join could select a
shadowed handler.

**Coverage.** At [8bfcc3a](https://github.com/e-wrks/cod-seed/blob/8bfcc3aa6c9e02e01c2058f841cd790fa1317d16/booter/cod/semantics/NameResolution.cod#L5517-L5565)
different chain heads obscure the entire prefix. Both booters rejected
the report at the first call. A caller installing 65 around both calls
and printing its own units afterwards obtained **73 73 65**. The trusted
seed ran the original with **73 73**. The booter now checks
[Units.cod](../workloads/level-2/installation-scopes/Units.cod) under its
own bindings. For scalar needs that the prefix leaves open, check each
relevant callable once per identity before publishing its family's needs.
Keep the original prefix available to consumers requiring a particular
activation. The [join controls](../workloads/level-2/installation-scopes/README.md#definite-scalar-effect-supply)
compare both checked drivers with the seed.

### Effect supply on loop edges

Replace the body of `demo` in [Units.cod](../workloads/level-2/installation-scopes/Units.cod)
and keep the calls in false, true order.

```cod
defer { behave @print(@units) };
while (flag) { break }
effect @units <- 78:UInt64
behave @print(91:UInt64)
```

Expect **91 78 91 78**. Both the false test and the break reach 78
before the procedure drains. Substituting `for (i in (0 .. 2)) { continue }`
gives the same trace. A `return` in place of the original break skips
78 and requires incoming supply on the true path.

**Follow the checked loop destinations in the [per-symbol walk](#effect-supply-at-joins).**
Use the existing [loop and completion facts](../booter/cod/semantics/CompletionChecking.cod)
for reads, calls and [pending actions](Cleanup.md#pending-actions-in-loops).
Apply intervening cleanup before merging each arrival.

* Route normal body completion and a matching `continue` to the next
  [while test](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#conditional-loops),
  range step, [cursor advance](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#direct-iteration-over-an-iterable)
  or producer handoff. Preserve failures at each reached operation.
* A matching `break` goes straight to the loop exit. Include exhaustion
  and the zero-visit path, taking any zero-visit `else` only on that
  path. A case break, return or replacement from a finalizer follows
  its own checked target.
* A [single-brace iteration](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#loop-body-scope)
  shares its enclosing scope. Keep the installation restriction even in
  skipped bodies. Check joins inside an explicit `{{ ... }}` with the
  usual rules, then drain it and restore its entry bindings on exit.

**Earlier coverage.** Both f98c058 booters require an extra binding for both
loops above. The trusted seed prints the expected traces. The booter's
[flat scan](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/semantics/SymbolicBindingChecking.cod#L386-L407)
reports both transfers as departures. Without a loop consuming them,
[the sequence](https://github.com/e-wrks/cod-seed/blob/f98c0583e9cefc01f3757c8cf687a3124c037423/booter/cod/semantics/SymbolicBindingChecking.cod#L470-L489)
loses the pending read even though it was registered only once.

**Scalar supply.** The [checker](../booter/cod/semantics/SymbolicBindingChecking.cod)
uses the same literal endpoints for compact and grouped unsigned
exclusive unit ranges. A zero-visit body owes no delayed use of its own.
One visit can fail before adding a registration, but cannot fail at a
second visit. Other selectors retain possible repetition unless the
checked body has no surviving advance. For a selected cursor, factory
and initial test and selection precede registration. Advance and later
test and selection can fail with work pending. An intrinsic array
requires no such calls. See the
[paired examples](../workloads/level-2/installation-scopes/README.md#pending-actions-at-control-destinations).

### Binding availability and activation

Both calls to `demo` use the same method for `@step`. The second call
installs it again under a different rate.

```cod
default UInt64
using symbol "std:io" @print
proc symbol @step() -> UInt64;
val symbol @rate:UInt64;
proc @step() -> UInt64 { return @rate }
proc demo(flag:bool) -> void {
    effect @rate <- 17:UInt64
    effect proc @step;
    if (flag) { effect @rate <- 41:UInt64; effect proc @step }
    effect @rate <- 59:UInt64
    behave @print(perform @step())
}
demo(false);
demo(true);
```

Expect **17 41**. Change only `perform @step()` to `behave @step()` for
**59 59**. The active handler determines which bindings to replay.
Current-context invocation reads the current rate. See CoD v0.8.2
[procedure call forms](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#procedure-call-forms).

**Use separate types for availability and selection.** For every
[symbol kind](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#declaring-a-symbol-by-kind-or-by-type),
reuse the [same join](#effect-supply-at-joins) for one canonical symbol
and kind at a time, including [deferred uses](#effect-supply-for-defer).
The three states of `ScalarSupply` answer only whether a reached use
needs incoming supply. They carry no target or activation. Different
installations on two arms can both supply the symbol.

Require the appropriate [checked operand or call](../booter/cod/semantics/NativeDeclarations.cod)
at each access or invocation. For example, a `DynamicHereCall` identifies
the contract for looking up the live exit. A procedure call that replays
bindings requires its checked activation and replay mode. Type these
parameters so a supply flag or a bare declaration index cannot be passed.

Preserve a common selection when it remains valid on every reaching path.
When selections differ, use the existing active binding if every
alternative satisfies the operation's contract. If a consumer requires
a unique selection and lacks it, diagnose that limit at the use.
Apply this distinction from [declaration demand](../booter/cod/semantics/DeclarationDemand.cod)
through [operand checking](../booter/cod/semantics/OperandChecking.cod)
and lowering. No new dispatch mechanism is needed.

* For `ref` and `ptr`, keep the [target, owner and layout](OwnerRelativeReferences.md#layout-belongs-to-the-selected-target),
  access and lifetime. An installed null `ptr` still has a binding.
  A [view](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#borrowing-a-lexical-record)
  retains its actual slots and owner associations.
* Read bits and function values from the active binding. Preserve the
  receiver and owner of a functor value. Keep each resource's authority
  and release obligations.
* For a scoped procedure, retain the selected handler, supplying activation
  and [replay mode](#dynamic-symbol-replay). A `here` exit needs its live
  slots and [return and failure destinations](Cleanup.md#outward-returns-during-cleanup).
  Recursive entries at one source site have distinct activations.

**Bootstrap implementation.** [Operand preparation](../booter/cod/semantics/OperandChecking.cod)
links already encountered procedure installations within each lexical
scope. Keep a proved exact selection first. Otherwise, at the call,
consider only candidates in the still enclosing scopes of this callable.
A later installation, an unrelated callable and a completed inner scope
cannot contribute. The checked call identifies either a common named
method and shape or one inline handler. Different named activations of
that method still have different snapshots. [Object planning](../booter/cod/object/ScopedObjectPlan.cod)
uses the live descriptor for the former and the checked handler with
its live frame for the latter.

[Supply checking](../booter/cod/semantics/SymbolicBindingChecking.cod)
must independently establish a local installation on all reaching paths
for these calls. Keep the same per-symbol paths for references, views and
`here` needs through joins and drains. Apply the local loan check after
this proof. Installing a `here` exit does not execute the departures in
its body. A real departure before the installation still matters to any
pending action.

[Binding comparisons](../workloads/level-2/installation-scopes/bindings.py)
include the rates above, independent recursion, changes of target and
absent paths. The booters at 857e77b lost the named selection after
the branch. They already handled the view controls. A mixture of inline
and named candidates without a proved exact selection remains outside
the bootstrap profile, even when an earlier shadow could be ruled out
with more precise reachability. Keep this limit separate from the
language rule and from the one-word capture limit for incoming loans.

**Installing a lexical word.** A direct `effect @cell = a` can be
the first loan of a local `UInt64`. The [word planner](../booter/cod/object/LexicalSpanPlan.cod)
places the lent declaration even when the other arm lends a different
word. A read selects the position and the supplying anchor together
from the paired symbol cell. Restore both on scope exit. For a write,
keep that selection across the right operand. It can reinstall the
symbol and move the backing. Resolve the saved position for the store
and use the new installation for the next read.

A borrowed argument keeps its selection across later arguments. The
[trusted seed](../seed/lang_llvm.hh) uses its existing direct view tag
for proved fixed storage and a relative position for a word in a span.
Keep the owner identity for either choice. Only the relative choice
uses the span controller. A supported value function can receive both
forms of the loan. See the [moving comparisons](../workloads/level-2/installation-scopes/README.md#availability-and-the-active-binding)
and [sources of managed offsets](OwnerRelativeReferences.md#sources-of-managed-offsets).
The booter also keeps its lexical `UInt64` pointer symbol in this pair.
The span reserves its header before the first word. Position zero
therefore preserves the existing absence convention, with the owner still
supplied. Take the pair once for a case. A present arm keeps the
selection even if the arm clears the symbol before growing the backing.
The seed has a separate limit on binding this pattern. Regional symbols
and other payloads retain their own placement requirements.

### Effect supply for defer

In [Invoice](../workloads/level-2/installation-scopes/Invoice.cod), put
these two registrations together at the start of the callback.

```cod
defer record(@units);
defer { record(@units) };
```

Append `effect @units <- 79:UInt64` after the last `record(@units)` in
`demo`. Expect **78 81 73 79 81**. The block runs first at exit and
reads the supplier's 79. The call still prints the argument prepared
under the receiver's 81. Change only the callback to `invoice() {{ ... }}`
and expect **78 81 81 81 73**. Both actions now run before the receiver
returns. The inner scope has already restored 81.

**Prove each use at its execution point.** Apply the same
[per-symbol check](#effect-supply-at-joins) to direct reads and helper
calls under CoD v0.8.2 [deferred registration and execution](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#deferred-registration-and-execution).

* At registration, check the callable and prepare each argument once
  under the active bindings. A later installation cannot supply an
  earlier argument. Keep this answer separate from the requirements of
  entering the saved callable, even when both share a call site.
* At the [owning drain](Cleanup.md#effect-supply-during-cleanup), check
  the invocation's current-context requirements and each reached use in
  delayed code. If `show()` reads `@units`, both `defer show()` and
  `defer { show() }` need it there. Apply installations inside delayed
  code in execution order.
  Preserve [replay](#dynamic-symbol-replay) from the selected activation.
  Keep owner, access and lifetime proofs separate.

Use the [completion links](../booter/cod/semantics/CompletionChecking.cod)
for `registration` on the deferred invocation and `delayed_action` on
delayed code. Start the block with the bindings that survive to its
drain. For each canonical symbol and kind, use the existing
[join](#effect-supply-at-joins) on the paths carrying that action to
its drain. A path without a successful registration contributes
`Unreached` for that action alone. An unsupplied arrival keeps the
incoming requirement unless the delayed body itself establishes supply
before the use. A callback or repetition alone cannot invalidate a proof.

In [SymbolUses](../booter/cod/semantics/SymbolicBindingChecking.cod),
keep `available` at preparation separate from `drain_supplied` at
execution. Set the latter only when every relevant arrival proves
supply. Keep any unproved need in the family requirements.
The active value can still change before the drain. No runtime snapshot
is needed.

**Coverage.** At [dde7bb2](https://github.com/e-wrks/cod-seed/blob/dde7bb2b3e6732cb7cfb4a3d774e66ad4131f4cc/booter/cod/semantics/SymbolicBindingChecking.cod#L423-L474)
both booters rejected both variants at `demo()`. An outer caller installing
65 around that call and printing its own units afterwards got the expected
traces followed by 65. The trusted seed ran both variants directly.
The [scalar controls](../workloads/level-2/installation-scopes/supply.py)
now exercise both drains without 65. A delayed block starts behind its
own prefix barrier. The checker can prove a local installation there, a
binding that survives registration, or a later installation proved for
the pending action. Keep borrowed targets and selected activations
subject to their own checks.

### Receiving deferred calls

In [Active.cod](../workloads/level-2/callback-transfers/Active.cod), replace
both occurrences of `return go()` with `defer go(); return 91:UInt64`.
The stored action in `attempt` and the selected method in `test` both
invoke the active `@reject`. Expect **41 42 99**. At [dde7bb2](https://github.com/e-wrks/cod-seed/blob/dde7bb2b3e6732cb7cfb4a3d774e66ad4131f4cc/booter/cod/object/ModuleLowering.cod#L16429-L16523)
both booters gave **91 91 91**. Change only the registrations to
`defer { go():void }` and both give **41 42 99**.

**Let the checked operation determine what the drain can receive.**
Use the existing call alternatives to distinguish three cases at emission.

* A CoD invocation delivers its complete outcome to the ordinary call
  receiver. Require the result slot together with the target and failure
  information whenever the call can carry a `here` departure. This includes
  a `void` helper and a call whose ordinary result is discarded. Preserve
  any local call destination established during preparation.
* An operation that reports only status supplies that status to its
  existing failure check.
* A receiver projection that enters no function supplies no call outcome.
  It cannot read the previous call's target.

Have the producer return the corresponding typed alternative. Match it
exhaustively at reception. Only the receiver can pass a completion to
the drain. Remove the optional `here_result` argument that lets a caller
pass `no_node()` to skip reception. [Discard](Results.md#discard-and-reception)
applies only to the ordinary result. Reuse the [delayed continuation](Cleanup.md#outward-returns-during-cleanup)
for cleanup. This is a compiler type distinction with no ABI change.

Keep [registration](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#deferred-registration-and-execution)
unchanged. In `defer record(read())`, a departure from a value-producing
`read()` prevents registration. In `defer { record(read()) }` that call
runs at cleanup. Sharing reception preserves both evaluation times.

**Implementation.** In [ModuleLowering](../booter/cod/object/ModuleLowering.cod),
`enter_prepared_call` writes a fresh `DeferredOutcome` through a mutable
formal. The receiving helper matches the same cell through a readonly
formal. An unwritten outcome is an emission error. Only a
`DeferredCallOutcome` carries the result slot and optional local call
destination. A fixed launch keeps that destination until entry, when
the result takes over its slot. A formal or installed callback keeps
its descriptor until entry instead. The native status alternative carries
the status and source site for the existing guard. A print or receiver
projection has no outcome to inspect. See the [prepared and delayed
callers](../workloads/level-2/callback-transfers/README.md#receiving-a-deferred-call).
A repeated here call would need its own prepared descriptor per
registration and remains outside this fixed path.

### Installation scope

[Invoice](../workloads/level-2/installation-scopes/Invoice.cod) prints
**78 81 73 81**. Its single-brace callback runs under the receiver's 81
and prepares a deferred print with that value. The inner full scope
installs 78 and restores 81. The receiver returns 81 and restores the
supplier's 73. The supplier observes 73 before draining the prepared print.

Apply CoD v0.8.2 [loop body scope](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#loop-body-scope)
and the [here installation rule](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#effect-installations-in-here-callbacks).
The ordinary loop body, its empty alternative and every single-brace
here body prohibit direct installations. A skipped arm still needs
checking. An unattached ordinary group inherits its enclosing context.

* The [seed](../seed/lang_syntax.hh) checks the written scope before
  normalizing callbacks. Preserve the single-brace restriction through
  a case even when the control destination changes. The
  [emitter](../seed/lang_llvm.hh) uses the existing activation for
  effect restoration and resource release. A loop adds no cleanup frame.
* [Name resolution](../booter/cod/semantics/NameResolution.cod) checks
  the installation before entering any body it supplies. Use the loop
  arm, callback form and delayed execution context. An enclosing full
  scope or callable resets those restrictions. A deferred call prepares
  its arguments at registration.
* [Lowering](../booter/cod/object/ModuleLowering.cod) uses the checked
  full scope to group installations by symbol and restore them on exit.
  An outline or delayed action can execute that scope. Preserve the
  supplying invocation and [defer destination](Cleanup.md#defer-destination-and-repetition)
  through forwarding. Decide separately whether the site can register
  more than once before that scope drains.

See the [controls and limits](../workloads/level-2/installation-scopes/README.md).

## Thread-local slots and variable-length state

**Engineering decision for both bootstrap compilers.** Determine every
TLS slot's size and alignment at compile time. Variable-sized TLS slots
are unsupported. Prefer static allocation in native TLS. If the target
platform or loading model cannot supply it, a fallback can allocate the
fixed layout per thread. Preserve fresh thread entry, isolation, nested
callbacks and restoration on every exit. Keep this choice internal to
the implementation.

For two threads installing the same symbol, plan one typed slot per used
declaration in the compiled program. Each thread gets its own instance.
A nested installation changes the contents and preserves the previous
binding for restoration. Re-entering CoD through C on the same thread
must still see that thread's active installation.

Size the slot for the [symbol's own storage category](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#symbolic-storage-categories).
A `UInt64` payload is independent of the supplying place. A borrowed
selection needs its target and owner evidence. If one symbol admits
several bounded representations, a tagged union sized and aligned for
all its alternatives is one option. Include any required presence state.
The largest alternative for an unrelated symbol has no bearing on this
slot. A fixed reference to a separately retained environment can also
keep the slot size independent of the environment size.

Consider recursive calls installing `@quote`. One slot locates the
current installation. Each still-live activation must preserve its own
predecessor and any release obligation. A union only accommodates one
alternative at a time. Restore each predecessor on return and on failure.
Check a callback inside the innermost call and another after unwinding
one level. Neither a particular union layout nor a maximum nesting depth
follows from the language contract.

The [seed](https://github.com/e-wrks/cod-seed/blob/04c7a869a1a572a20978f5f64d703dfe12e652f6/seed/lang_llvm.hh#L9173-L9186)
declares typed TLS globals for used symbols. The [booter's LLVM provider](https://github.com/e-wrks/cod-seed/blob/04c7a869a1a572a20978f5f64d703dfe12e652f6/booter/shared/native/llvm/cod_llvm_commands.c#L2217-L2233)
looks up a reference cell by module and declaration while emitting code.
Both examples specify a fixed cell with LLVM's general dynamic TLS model.
That model describes how to find the instance. It does not imply a CoD
dictionary lookup or a fresh heap allocation for each installation.

To verify static allocation on a target, check the linked image and the
loader's behavior. The IR alone establishes only the declared layout and
access model. A compiled offset cannot serve as persistent symbol identity.

Keep growing data outside TLS slots. For example, the
[cause history](Cleanup.md#cause-history-and-reporting-under-allocation-failure)
uses a fixed TLS header referring to a separately growing record array.
Its length places no additional demand on the thread's TLS layout.

## Stored selections and live slots

In [Lexical](../workloads/level-2/loan-forwarding/Lexical.cod), `update`
binds `saved` to the current target of `output`. Move the rebind
`output = spare` to the end of a supplied body. Grow the backing, write
59 through `spare` and 41 through `saved`, then invoke the body twice.
Reading `output` and `saved` at each entry must give **41 41**, then **59 41**.
The second visit sees the rebind. The saved reference still sees the
write to the original target.

**Adopted for the seed and booter.** Use the operation to choose between
two [compiler types](OwnerRelativeReferences.md#representation-decision).
CoD v0.7.3 [direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Calls.md#direct-lexical-access)
applies to both a local `effect proc` body and a synchronous `here` body.
The same body can use both bindings above.

| Operation | Required input | When to select |
| --- | --- | --- |
| Capture a live binding | `ReferenceSlot` identifying the supplier's slot under owner S, the target owner O and the target layout | Load the slot's current position at each use. Only a permitted rebind can change the slot. |
| Save the current reference | `TargetLocator` for a required target or a [managed pointer selection](OwnerRelativeReferences.md#pointer-copies-captures-and-forwarding) for a nullable one. Both require O and the target layout. | Save the relative position or permitted absence once at preparation. Later writes to a selected target remain visible. |

Give each helper the type it consumes. Use a sum only where both forms
are legal. Unpack to descriptor words only at emission. Rebinding
requires a slot. Writing through a reference depends
on [target access](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Storage.md#binding-access-and-placement).
Binding `saved` creates its own slot, so live access to `saved` follows
that slot. Preserve explicit absence, initialization checks, lifetime
and cleanup. A stable address of a supplier's offset slot can identify
the binding. Neither form can retain a resolved target address.

* **Prepare.** Use the checked placement and [physical layout](OwnerRelativeReferences.md#layout-belongs-to-the-selected-target)
  to register or reuse an `OwnerBinding` for O in the receiving activation.
  Require that binding to construct the managed capture. Share the owner
  across distinct slots and relay it through each intervening body.
  Diagnose missing evidence at the use.
* **Enter.** Bind all borrowed slots before selecting the backing from
  each imported owner view. Reuse the [existing entry logic](OwnerRelativeReferences.md#other-lexical-suppliers)
  for this invocation. Resolve each position only at immediate access.
  This needs no extra pass, runtime tag or owner table.

**Counterexamples at [6d483fb](https://github.com/e-wrks/cod-seed/commit/6d483fbd45779e9f877e4e8f7320384a49def7f5).**
With the [eight C rows](OwnerRelativeReferences.md#layout-belongs-to-the-selected-target),
reading `rows.size` alone inside [invoke](../workloads/level-2/loan-forwarding/Invoke.cod)
failed on the first booter. Reading a saved readonly field in the same
body supplied the missing span and the size read gave 8. Each capture
must establish its own owner requirement.

In a scoped handler on the first booter, forwarding `saved` from
`update` to a borrowed scalar input supplied its owner view. Adding a
direct read still failed for lexical storage. The seed's scoped handler
kept the owner but saved a resolved lexical address across movement.

**Already placed targets.** The [position plan](../booter/cod/object/LexicalSpanPlan.cod)
identifies the owner for a lent local, a retained selection or an
array header in a lexical span. The supplying declaration indexes
the checked position and layout. Both [scoped procedures](../booter/cod/object/ScopedObjectPlan.cod)
and [synchronous bodies](../booter/cod/object/HereObjectPlan.cod)
register the required owner independently of any sibling. The latter
relay the dependency through each intervening outline. A scoped
descriptor borrows distinct supplying slots and a shared owner word.
On entry, borrow every slot before selecting any incoming backing.
Select it for that invocation, even for a handler installed recursively.

In the seed, use the same [scalar placement](../seed/lang_lexical_spans.hh)
for the two sides of each frame capture. The first capture follows
the explicit inputs of a local handler or the selected receivers of
a synchronous body. [Loan preparation](../seed/lang_llvm.hh) takes
a fixed selection's offset or the live offset slot. The activation
already carries the owner identity. In [the moved lexical caller](../workloads/level-2/loan-forwarding/captures.py)
the fixed selection reads 17 then 41 after the original name changes.
A helper reading the same field must agree with the direct read.
An array in fixed seed storage remains a separate control.

### Capturing a nullable binding

In the [regional field caller](../workloads/level-2/array-element-loan/regional_fields.py),
let the present arm of `case opt` bind `seen` to the UInt32 field in
row 1. Clear `opt` inside that arm. A local `effect proc` or synchronous
`here` body reading `seen` must still see the 59 written to that field.
A body inspecting `opt` now takes the null arm. Each use follows its own
supplying slot under CoD v0.8.0 [direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.8.0/spec/Calls.md#direct-lexical-access).

**Adopted for both compilers.** Pass each live capture through every
relay as a `ReferenceSlot`. It identifies the supplier's slot under S and carries
the actual target owner O and physical layout even while empty. Read
the current position on each use and check presence before resolution.
The present arm establishes its own selection under O. Reading `seen`
must never reload `opt`.

At [a11b07f](https://github.com/e-wrks/cod-seed/commit/a11b07f1c5dc340d33bdd56b2e7dfdded577753e)
both booters emitted a scoped handler that received the offset and
requested four bytes but read an uninitialized local region controller.
The linked program failed even without movement. The null arm skipped
the handler. Capturing the field directly reproduced the same failure.

Reuse the [here owner alternatives](../booter/cod/object/HereObjectPlan.cod)
for the [scoped supplier](../booter/cod/object/ScopedObjectPlan.cod).
Choose `CapturedRegionController` or `CapturedOwnerWord` once from the
proved placement. Use that choice to populate the descriptor and, on
entry, bind the slot that [resolution](../booter/cod/object/ModuleLowering.cod)
will read at access. In the seed use the existing slot and owner binding
for that activation. Share one context per proved owner within each
activation while keeping the captured slots distinct.

**Scoped implementation.** The scoped planner selects a controller
for a checked local region acquisition or transfer. It keeps the existing
owner word for an incoming view. Installation and entry use the same
projection of the planned source. Each role contributes one owner entry
for the captured fields. After borrowing the frame slots, entry selects
the backing only for incoming views. The handler reloads a live reference
on every call. Clearing the original pointer leaves the present arm's
slot unchanged.

The [scoped field workload](../workloads/level-2/array-element-loan/scoped_fields.py)
varies controller identity independently of field width. Two fields in
one region produce 100 from 59 and 41. Distinct regions produce 72
from 59 and 13. An earlier attempt to pass an inline owner alternative
by reference stopped at an unsupported sum projection during bootstrap.
The scoped code matches the same alternatives directly.
[The planner at ab0cf0e](https://github.com/e-wrks/cod-seed/commit/ab0cf0ea1a9881824ef1034938d7ba17de2dc873)
names each imported storage alternative before writing the local
supplier entry. This workaround for [nested construction](BackingAndConstruction.md#nested-construction)
adds no descriptor slot. Direct pointer capture and the seed's regional
handler admission remain separate limits.

### Dynamic symbol replay

Two activations can install different bindings for the same symbol.
For a [symbolic procedure](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Calls.md#procedure-call-forms),
`perform` replays the required saved bindings and `behave` uses the current ones.
In either case the method's direct lexical access follows its supplying
activation.

For a stored image the [shared runtime](https://github.com/e-wrks/cod-seed/blob/04c7a869a1a572a20978f5f64d703dfe12e652f6/booter/shared/runtime/cod_lang_runtime.c#L98-L130)
computes the total size before allocation, appends nested images and
records their relative positions. That representation carries no proof
of a captured target's lifetime. For live access follow the supplying
activation and checked slot. Carry writes and invalidations through
defaults, nested calls, delayed work and each control destination.
A type-only query must still check the operation without executing it.

A reference symbol needs the actual owner supplied at installation or
capture even if no formal supplies it at invocation. Track that evidence
through saved `perform` bindings and through restoration after shadowing.
Reject consumption while a hidden or replayable selection still needs
the owner. Removing an unavailable-owner diagnostic or copying an image
cannot supply that proof. Review the [seed lookup](../seed/lang_llvm.hh),
[booter binding checks](../booter/cod/semantics/SymbolicBindingChecking.cod)
and [selection through an action](ComposedActions.md) together. This
remains a review boundary for escaping or unresolved uses.

## Implementation and limits

[Issue 4](https://github.com/e-wrks/cod-seed/issues/4) and the
[booter pipeline](../booter/docs/CompilerPipeline.md#fixed-calls-in-the-booter)
map the two programs to [sending](../booter/cod/semantics/ArgumentSending.cod),
[receiving](../booter/cod/semantics/ArgumentReceiving.cod) and
[binding checks](../booter/cod/semantics/SymbolicBindingChecking.cod).
[CheckOrder](../workloads/level-2/argument-defaults/CheckOrder.cod) gives
`1234 1111 1234`. Compare [callback supply](../workloads/level-2/here-view-supply/),
[cap members](../workloads/level-2/cap-members/) and
[deferred action selection](https://github.com/e-wrks/cod-seed/commit/0ac8a3fed9d9bc0e0915cb0b85ad4e6bf55099fc). The exercised fixed scalar and
owned cases leave more general defaults and competing transfers open.
[Trusted translation](../seed/lang_seed_bodies.hh) does not provide
the booter's family-wide checks or explicit tail transfer lowering.
