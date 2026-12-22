# Backing growth while a caller is suspended

In [Move](../workloads/level-2/loan-forwarding/Move.cod) the caller lends
a rank of 17 and a last field of 73. The callee allocates a large array
in the same region, then sets the rank to 41. With a small logical limit
the handler must still see 17. In both cases the last field stays 73.
A growth failure that loses the old mapping breaks even the handler.
The [lexical caller](../workloads/level-2/loan-forwarding/Lexical.cod)
adds a saved selection and a rebind before the allocation.

CoD v0.7.1 [graph edges](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#graph-edges-and-backing-movement) ·
[region options](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#region-construction-options) ·
[private publication](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Regions.md#publishing-a-private-graph)

## From a request to a live extent

Use a contiguous virtual span for the dynamic storage of a lexical
activation. Materialize it on first demand. A grouping block creates no
new owner. Each overlapping activation, including recursion, needs its
own storage. Keep the anchor with the current base and allocation state
outside the moving span. A saved [target](OwnerRelativeReferences.md)
retains its own offset. A saved slot may have a different owner.

1. Compute the aligned offset and exclusive end in temporary state.
   Include the reserved prefix, root, headers and padding. Check arithmetic,
   the format limit and any hard byte ceiling before committing an extent.
   Page rounding can map more bytes than the program may allocate.
2. Keep the current mapping if it fits. For the first lexical allocation
   obtain enough whole pages for the request. On subsequent growth find
   the final size by checked doubling up to the applicable ceiling and
   request it in one operation. Preserve the alignment of every live
   object at its original offset. Over-aligned objects may constrain
   the next base beyond page alignment.
3. Extend in place where possible. Otherwise remap the existing pages as
   the prefix of the larger span and provide its tail. This preserves
   offsets without payload copying or edge repair. It can still require
   page table work. Finish fallible preparation before any operation
   that could invalidate the old view on success.
4. Publish the usable base and capacity before advancing the used extent
   or allowing another access. Installation after losing the old mapping
   must be infallible. Retire any remaining old views with the matching
   host operation. On failure discard temporary resources, keep the prior
   mapping and logical extent and report the failure once. Earlier effects
   stand. The continuing owner still has one cleanup obligation.

For a private RAM region or DBMR builder, round the initial `capacity_hint`
to the nearest whole pages subject to the actual minimum layout and host
granularity. Where available, the commitment hint can use the requested
size. Residency is a host decision. A logical refusal raises
`RegionCapacityExceededError`. Failure to obtain RAM can raise
`OutOfMemoryError` even after a reuse miss. Keep backing on the chosen
filesystem through [private DBMR growth](StoredGraphs.md#keep-the-publication-point-explicit).
An existing readonly image uses its recorded extent.

## What the Linux runtime does

Both compilers use the [same runtime](../booter/shared/runtime/cod_lang_runtime.c).
At [04c7a86](https://github.com/e-wrks/cod-seed/tree/04c7a869a1a572a20978f5f64d703dfe12e652f6)
the three paths differ.

| Consumer | Reservation and growth |
| --- | --- |
| [Lexical span](https://github.com/e-wrks/cod-seed/blob/04c7a869a1a572a20978f5f64d703dfe12e652f6/booter/shared/runtime/cod_lang_runtime.c#L643-L678) | `grow_lexical_pages` starts with an anonymous mapping. It bounds doubling before one `mremap` with `MREMAP_MAYMOVE`. The [reserve operation](https://github.com/e-wrks/cod-seed/blob/04c7a869a1a572a20978f5f64d703dfe12e652f6/booter/shared/runtime/cod_lang_runtime.c#L1206-L1244) commits usage only on success. |
| [Growable region](https://github.com/e-wrks/cod-seed/blob/04c7a869a1a572a20978f5f64d703dfe12e652f6/booter/shared/runtime/cod_lang_runtime.c#L373-L398) | `grow_region_pages` asks for the page-rounded required extent. It uses the same remapping operation without the lexical doubling policy. |
| [File builder](https://github.com/e-wrks/cod-seed/blob/04c7a869a1a572a20978f5f64d703dfe12e652f6/booter/shared/runtime/cod_lang_runtime.c#L403-L427) | Reserve file blocks before remapping. A failed remap can leave blocks available on retry. The file extent and the logical extent can therefore differ. |

Trace the [seed plan](../seed/lang_lexical_spans.hh) and
[booter plan](../booter/cod/object/LexicalSpanPlan.cod) for the particular
caller. The [implementation map](OwnerRelativeReferences.md#implementation-map)
identifies migrated paths. A retained address in an argument, return,
callback or cleanup record can outlive a base even with correctly encoded
fields. Keep the earlier per-extent paths visible until their consumers
can survive a move.

## Host alternatives and discriminating observations

These are engineering candidates from the host design review.
Only the Linux path above describes code in this revision.

* On [Linux](https://man7.org/linux/man-pages/man2/mremap.2.html), keep a compatible
  mapping. A stricter alignment may require a controlled destination.
* For macOS, investigate [`mach_vm_remap`](https://developer.apple.com/documentation/kernel/1402218-mach_vm_remap)
  with `copy=false` into the reserved prefix and add the tail before
  relinquishing the old view. See the [XNU implementation](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/vm/vm_user.c).
* For Windows, consider pagefile-backed sections from first allocation,
  [placeholders](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc2#examples)
  split to match each view and [`MapViewOfFile3`](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapviewoffile3)
  to assemble the original views and the tail contiguously. Keep the old
  views until the full replacement works. File-backed growth needs its
  own mapping and publication evidence on each host.

Use the [forwarding observer](../workloads/level-2/loan-forwarding/README.md#prepared-loans-across-growth)
and the [suspended native frames](../booter/docs/LLVMInterop.md#regional-loans-across-callbacks)
to distinguish actual movement from growth in place. A request spanning
several doublings should leave the prefix readable and the tail writable.
A refused request should leave the previous allocation and cleanup usable.
Separate a hard ceiling from physical growth. In a deque, derive a limit
that admits two nodes and refuses the third from the root and the actual
aligned layout at that width. A small sizing hint alone can fit all three
in one page. A host API description cannot establish these outcomes.

## After owner cleanup

A bounded whole-span cache is a design target. The Linux release path
above releases the storage. For a cache, finish ordinary cleanup on every
departure before ending the owner and offering its span. A hit starts
another owner at an empty prefix. Old bytes supply no initialization or
loan evidence. A nested live invocation cannot take that span. Budget idle
address reservations separately from retained pages. Release pages or
the whole span under the appropriate limit. A transferred live region
stays live. Finish publishing or discarding a private file before reuse.
Never charge a published image to this idle pool. This differs from
[recycling an extent inside a live owner](BackingAndConstruction.md#initialization-and-live-reuse).

## Future production reservation profiling

For `e-wrks/cod` only, give each initial reservation site a number and
source location stable across runs of a compatible artifact. Tie overrides
and observations to that site table. Combine repeated and recursive
observations at the site while preserving independent live owners. Report
lexical, RAM and private file sites separately. Record effective initial
size, observed growth range and a recommendation based on aligned demand.
The capacity reached after doubling can overstate the useful initial size.

Prefer an explicit per-site override to a source pragma, constructor hint
or default heuristic. Preserve evaluation of all written inputs once in
order. Only the initial reservation changes. The hard limit, subsequent
growth, root layout and filesystem remain in force. A catalog run with
lexical scratch, a RAM build and a file builder beside a live old reader
can distinguish the sites. Changing one region's hint must leave the
others and the reader unchanged. Observe idle reservations and pages
separately. The flag names, pragma spelling, defaults and retention
controls remain open.
