# Publishing and reopening a typed graph

[ParcelLayout](../workloads/level-2/declaration-identities/ParcelLayout.cod)
stores a reference to a 16-byte Parcel. Opening a matching file reads mass
12. Swapping the mass and volume fields preserves size and declaration UUID.
The reader must take the type assertion handler and give 92. Validating
only the root or the file checksum would accept the wrong interpretation.

[CoD v0.7.1 DBMR acquisition](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#dbmr-acquisition-modes) ·
[Publication](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#publishing-a-private-graph) ·
[Layout checksums](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#layout-checksums) ·
[Direct tags](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#same-branch-direct-tags-in-the-booter)

## Prepare the evidence on both sides

* Obtain the expected root schema from the receiving declaration independently
  of the image. Associate [definition identity](ModuleWorlds.md) and concrete
  arguments with separate evidence for the reachable layout. Preserve
  ordered fields, width and representation through recursion. In the
  bootstrap `cod-dbmr-graph-v1` profile, use a target-specific descriptor
  with an ordered shape table and local back references. Compare the
  complete metadata, including the full 32-byte layout digest.
* Store executable selections in graph nodes by tag, for lexical as well
  as regional graphs. Keep the same-owner receiver edge distinct from the
  tag. A native entry address or a process-local table position cannot
  survive a new build. Preserve defining package and branch, qualified
  origin, kind, concrete arguments, invocation contract and relevant
  interpretation. Two instances with different data can share a method.
* For the booter's same-branch direct tags, prepare a unique compatible
  executable interpretation for each required selection. Reject missing,
  conflicting or incompatible meanings before granting access. Unused
  writer or reader selections need no counterpart. The production per-image
  type table and broader schema evolution remain separate work.

The booter [shares a schema recipe](../booter/docs/ModuleGraph.md#sharing-a-dbmr-schema-across-object-sites)
across uses of the same completed root in one object graph. Emit immutable
descriptors for both widths. For saved actions, [index eligible projection
pairs](https://github.com/e-wrks/cod-seed/commit/18d11f69fe7e09eb06ce5007e0692960e7a3b0c9) by shape and retain declaration order. Each individual
operation still evaluates its own path, width and owner and validates its
own image. Sharing a descriptor cannot validate a later file.

An [earlier finite example](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/AheadOfTimeExecutionPreparation.md#persistent-meaning-across-fused-worlds)
used definition-owned 64-bit identifiers and a small catalog in the
fixture root. It paired each key with size and alignment, reordered
definitions between builds and rejected exchanged meanings before
reading payloads. The example shows why a consistent catalog matters.
It does not specify today's stored format or prove schema evolution.

## Comparing builds in different directories

For a single Git package, associate the repository URL and stable branch
with its source root. Use package-relative defining names consistently
for both reachable schema types and the callable selections they define.
Build the reader independently with reordered declarations and renamed
imports. Its lookup needs one compatible executable interpretation for
each required tag. A traversal index or an absolute checkout path would
bind a saved choice to one build. See the
[rebuild example](../workloads/level-2/declaration-identities/README.md#rebuild-the-same-parcel-module).

## Keep the publication point explicit

Prepare operands before consuming a private owner. Build the persistent
image privately on the destination filesystem. For an anonymous builder,
the original directory determines that filesystem. A filename hint
reserves no final name. Never silently copy such a builder between
filesystems.

Check readiness, trim only the unused tail, preserve internal gaps and
offsets, finish the required checksum and flush, then install the complete
image under a fresh name without replacing an existing version. Before
installation a failure releases the consumed builder and leaves the
destination unchanged. After installation a staging cleanup failure cannot
withdraw a complete version. Process-exit visibility leaves power-loss
durability open.

Open an existing image readonly under its own mapping and owner. Check
completion, contents, width, expected layout and executable selections
before typed use. Readers write no bookkeeping into the image. Build edits
as a new private version. Keep format conversion such as YAML at the I/O
boundary, independent of region allocation.

## Implementation and limits

Compare the [seed emitter](../seed/lang_dbmr_llvm.hh), booter
[DBMR plan](../booter/cod/object/DbmrObjectPlan.cod),
[common emission](../booter/shared/lang_dbmr_llvm_c.h) and
[shared runtime](../booter/shared/runtime/cod_lang_runtime.c).
The [layout replay](../workloads/level-2/declaration-identities/README.md#open-a-saved-desk)
checks the two regional widths and independent metadata and payload changes.
[Saved report actions](../workloads/level-2/saved-report-actions/) additionally
exercise receiver compatibility. Rejecting an incompatible saved receiver
does not establish the ability to publish every new functor form. These
cases leave cross-branch migration and host-specific durability unverified.
