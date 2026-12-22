# Typed payloads and graph transfer

[Through](../workloads/level-2/product-transfer/Through.cod) starts with
crossed bindings to 10 and 20. An ordinary transfer writes through one
binding before reading the other. Both end at 20. A field list that maps
the edges preserves the two distinct incoming values. A snapshot of the
entire record would conceal the difference.

[CoD v0.7.1 operation selection](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Transfer.md#selecting-the-operation) ·
[Bits payloads](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#bits-payloads) ·
[Session](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Transfer.md#transfer-session) ·
[Joint initialization](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Transfer.md#joint-initialization-and-failure)

## Select the operation before emitting a copy

Select the destination once before evaluating the source once. Preserve
[each selection](OwnerRelativeReferences.md) through effects on either
owner. Use ordinary method selection first. For a derived operation check
private and inherited fields, declared policies and component requirements
in their defining interpretation. Publish those obligations with the type
so clients can check the operation without reopening private source.

H-567 and H-568 separate bits transfer, reference binding and ownership
transfer. Classify bits after substitution through the complete finite
product or sum. Transfer the typed initialized payload, including the
active alternative. Padding, inactive storage and stored offsets are
outside that payload. Use the destination representation. An intrinsic
transfer invokes neither constructors nor field initializers.

For unlisted fields visit inherited storage first, then declaration order.
Write through an existing reference or pointer, checking presence and
access. Preserve the binding. Run each selected component operation with
its ordinary effects. A departure skips later fields. For a recursive
derivation that cannot bottom out require a mapping edge or implementation.

## Map sharing and cycles

1. The outermost operation needing `@transfer` establishes an empty session
   after operand preparation. Share it with participating helpers and
   cleanup for that destination owner. A different destination owner needs
   a separate session. Pure bits transfer needs no map.
2. Register the evaluated root pair before descending. Key by actual
   source owner and selected target identity, including subobject identity.
   Preserve type, access and lifetime on lookup. Neither equal contents
   nor equal addresses establish sharing. A map grants no authority and
   keeps no owner alive.
3. On an unseen mapped edge, select eligible storage or reserve a typed
   target and register it before visiting children. A repeated edge reuses
   the registration. An explicitly called procedure still executes its
   body. Encode edges against the destination owner after possible growth.
4. An unfinished hit can connect an admitted cycle. It cannot supply a
   readable payload. Establish each target once and publish only after
   the entire dependent component and its cleanup succeed. Invalidate
   abandoned partial mappings even if a handler continues inside the same
   session. Earlier valid writes can remain. No implicit rewind is needed.

Check the correspondence in both directions. If two distinct source
children meet a destination whose edges already share one child, reusing
that child twice would merge the sources. Choose separate targets and
preserve every source observation still needed, including when both
graphs share an owner. Repeating the same pair is harmless. Reject a
proved conflict in an explicit registration. A conflict discovered at
runtime raises `AssertionFailedError` before changing the map.

## Implementation and limits

The [product transfer replay](../workloads/level-2/product-transfer/)
distinguishes the [seed's](../seed/lang_seed_bodies.hh) typed payload path
from the booter's [aggregate plan](../booter/cod/object/AggregateObjectPlan.cod)
and [lowering](../booter/cod/object/ModuleLowering.cod).
[Chain](../workloads/level-2/product-transfer/Chain.cod) checks 601 payloads,
a closing edge, actual movement and a capacity failure. The checked mapping
uses a fixed owner pair and transient records with two links, a type and
two locators. The fixed pair makes the source owner implicit. Session
storage stays outside the graphs.

Keep the [written correspondence](../workloads/level-2/product-transfer/README.md#a-written-correspondence)
distinct. The local procedural path uses seven transient words per pair
and checks the reverse association on the same scan. The intrinsic walk
uses an iterative work list. Written recursive calls use the native stack.
[Manager selection](../workloads/level-2/product-transfer/README.md#which-manager-receives-the-request)
covers a failed inner request and restoration of the previous pool. Those
managers decline storage, so this leaves recycled custom extents to check.

Linear lookup can take quadratic time. Replace it when measured graph
sizes justify an index that preserves identity through growth. The fixed
pair and fresh-child cases leave general user sessions, multiple component
procedures combined with mapping, and corresponding trusted translation
to verify separately.
