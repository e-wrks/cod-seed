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

A synchronous `here` callback accesses live slots of its particular
supplying activation. Preserve its lexical control destinations when
forwarding. Check zero, one and repeated invocations against the possible
updates, including rebinding, consumed owners and invalidated refinements.
Prevent escape beyond the supplying activation. A callable type can itself
retain a dependency through a default, even if the selected code reads
no local. See [stored values and live slots](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/CallableStorageAndHereAccess.md#where-stored-values-differ-from-live-slots).

## Dynamic requirements

Keep symbol identity, family publication and active installation separate.
Resolve a cap by its nominal identity. Preserve the promised invocation,
admitted operations, incoming ceiling and checked departures independently.
Including particular symbols cannot silently inherit a parent's operations.

Before 2.0, subtract definitely installed symbols at each use, then union
the remaining requirements across the entire visible family in its selected
interpretation. Include cleanup and calls made on behalf of the operation.
An audited inventory method can make `@audit` necessary even at a known
dictionary call. This conservative choice avoids a dependency on precise
reachability. Revisit it with a caller paying a recurring supply cost and
the [family-wide rule](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/SymbolicDynamicScope.md#family-wide-effect-requirements-before-20).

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

Suppose two activations install different bindings for the same symbol.
A stored selection prepared under the first must replay that selection
when required. A synchronous `here` operation can instead be required to
observe a later change to its supplier's slot. Encoding both with a raw
pointer into the supplier's frame would lose the first distinction and
could outlive that frame. Copying both would hide a later rebind.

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
