# Native C providers, LLVM bindings and scoped cleanup

Implementation and planning notes carried forward at extraction. The [build guide](../../README.md) describes the standalone bootstrap.

## Generated C providers for the first booter

Checked CoD declarations define the required C behavior interfaces. The seed and booter derive equivalent C contracts and generate provider headers and stubs. Generated code adapts arguments, results and callbacks and performs enforceable boundary checks. Separate handwritten C implements the operations and upholds the native resource protocols. The first booter statically links its providers.

Calls in both directions use synchronous `here` semantics. A body can use direct lexical access in its own supplying activation while that activation is live. Preserve actual owners, access permissions, bounded backing and ordinary or abrupt completion through each call. A provider lending its own native storage keeps that backing valid for its promised loan. A C borrower of CoD-owned storage follows the [owner and locator rule](#regional-loans-across-callbacks) through every nested call. A callback and its confined views cannot outlive the activation that supplies them. Ordinary feedback, provider failure and CoD abrupt completion remain distinct. Completion crosses the boundary with its original CoD meaning and observes the ordinary cleanup rules.

For the direct `source_use` call and the checked `with_source` relay, a supported single-brace callback can inspect the live return of its lexical supplier. The private callback descriptor retains that supplier's completion through the native call. A nested provider has its own live descriptor and loans. Protected replacement is delivered after native cleanup, while ordinary feedback follows the generated provider interface. If a replacement is canceled by a caught failure, later observations use the restored supplier return.

For [enum arguments, results and normal feedback](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/TypedEnums.md#generated-c-exchange), generate an exact-width carrier and namespaced constants. Validate C-originating normal values before exposing them as CoD enum values. For the [compiler status workload](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/TypedEnums.md#first-workload-and-acceptance), the launcher receives codes 0–7 through the ordinary result channel.

### Native package providers for nominal regions

Use the native handle constructor pattern for a nominal region's constructors and methods. The package declares the operations in CoD. The compiler generates the C header and adapter stubs from those declarations for the selected target. The author implements the declared entry points in separate C or C++ sources. Regenerating the interface preserves the implementation files.

Compile the generated adapter as C. A C++ implementation includes the generated header with C linkage. C++ classes, templates and RAII can implement the resource internally. Catch any C++ exception at the provider boundary and use the failure path allowed by the declared operation. Only a successful owning construction publishes the owner. On failure the provider releases the resources it acquired. Each published owner is released once through its designated cleanup. The booter’s [source revision provider](../native/source_provider.c) illustrates the existing handle pattern.

The generated parts and implementation agree on the target C ABI for that build. Rebuilding them together is the initial distribution model. Cross-release binary compatibility becomes a separate design question if an independently built provider needs to load into another release. The [nominal region contract](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/GraphGrainedMemoryManagement.md#opaque-nominal-region-types) governs type identity and method-only access. [Production package toolchain](CompilerPipeline.md#codup-toolchain-for-native-packages)

### Native callable kind and C linkage

Use `func "C"` when the operation can honor the ordinary [CoD function contract](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/SymbolicDynamicScope.md#callable-context-and-memory-access) using its explicit inputs, the owner selected at construction, and local resources. Use `proc "C"` when the implementation requires procedure permissions, including a call to an ordinary CoD procedure. This classification follows transitive behavior. A function may mutate an explicitly writable target, acquire a resource, or report a declared failure. Invoking a supplied synchronous `here` body hands control back to its supplier under that body's own permissions. These operations alone do not require a procedure declaration. The compiler checks CoD bodies and calls. For a handwritten provider, the declaration is a promise its implementation must uphold. Optimizers need independent evidence for memory-effect attributes.

Both callable kinds preserve the actual owner of a regional argument. The declaration’s callable permissions and C linkage alone specify no address or owner-word layout for that argument. [Regional loans across callbacks](#regional-loans-across-callbacks)

The first-host C interface exposes generated entries, arguments and synchronous callbacks. The actual [object writer](../cod/ObjectCompiler.cod) evaluates `@llvmSession` in CoD and supplies the selected handle to the native operation. For a borrow-only constructor, `in session` likewise supplies the actual owner to C. Private TLS slots and installed procedure entry addresses are outside the provider interface. A raw address cannot establish which installation applies on reentry, whether a loan remains live, or which binding context `perform` or `behave` requires. Code needing these operations can express them in CoD and pass selected inputs or an explicit synchronous callback across the boundary.

Check both frontends and generators on a CoD function constructing and inspecting a view under one of two live sessions. The provider must observe the selected owner. Compare with a CoD procedure selecting the session through its symbol. Reject that lookup in a function and reject a call from a function to a named procedure across C linkage. Preserve the declared kind through module selection, the generated loan representation, callback completion, constructor rollback and disposal. A concrete production migration case is [`path_ready`](../native/path_provider.c), which tests the explicitly supplied path owner.

**Implementation status.** Both the C++ seed and the CoD-written booter check `func "C"` and `proc "C"` declarations and generate adapters for ordinary `bool` results. The bundled [`path_ready` declaration](../cod/NativeSource.cod) returns `bool` and its caller uses it directly as a predicate. Linked C witnesses exercised both readiness states and invalid result bytes through the booter-generated adapters in both bootstrap modes. The booter verifies a procedure-supplied synchronous callback with supported feedback. Its source checker still rejects feedback obtained from a borrowed array element in the `NativeViews.cod` workload.

### Typed C views and independent values

The bundled path lookup uses a writable byte-array view for an immediate C leaf. The loan requires ready contents and a writable target, with a const owner role supplying the actual placement and extent. Its generated accessor returns writable bytes. Both the terminated lookup input and the output buffer carry their actual regional owner and byte offset. The leaf completes the copy before returning, so CoD can copy the result into the caller's lifetime before releasing the scratch region.

The generated interface describes each CoD type exposed by a native signature and the operations permitted on its borrowed fields. Give C the field types, layout and access it needs for that signature. A borrowed object view pairs that description with the actual owner or lender, owner kind, addressing convention, bounds, access and duration of this loan. C can identify these through the generated type or the call’s resolution context. For a generic `in O`, use the owner selected at the call. Multiple fields can share the context. Use the owner of the selected target even when a reference binding lives elsewhere. A type or a numerical address alone cannot distinguish two live owners.

| Target owner | Interpretation available to the C provider |
| --- | --- |
| `static` | A readonly program-image target with its declared layout and image lifetime. |
| `handle` | A provider-supplied absolute pointer associated with the particular live lender and its bounded loan. Permission to write depends on the lent target. |
| `crt` | A native absolute pointer into a manual heap allocation. An interior borrow carries its stated access. Whole-allocation release has its own authority. |
| Backed lexical scope or intrinsic region | The actual backing and its pointer width determine the layout. Stored nullable graph edges are unsigned owner-base offsets with zero for null. The view distinguishes the backing kind and its access, including an immutable opened DBMR. |

For example, a provider reading an exposed catalog link uses the field layout for that catalog’s `ptr_bits`. A nonzero edge selects a target in the same catalog. A writable, rebindable link admits a compatible target in that owner, encoded at the field’s width. Readiness and target access apply separately. After a callback, resolve the originally selected target again before access. The existing [generated providers](../cod/providers/ProviderViews.cod) implement selected array and record views. Their `DIRECT`, `REGION` and `LEXICAL` resolution modes cover those paths.

The [catalog record workload](../../workloads/level-2/native-catalog-record-loans.cod) lends rows from two ordinary regions in one mixed `here` call. The generated scalar getters and writers use the declared `UInt64` field type and the offsets for the actual owner’s pointer format. A link getter reads one owner-relative edge and returns a typed view of the selected child. An absent nullable edge carries the owner with count and offset zero.

Compatible child views within a provider signature share a C type based on the nominal child and its effective access. The field-specific typedefs keep their own accessor names. Writable and readonly child types are distinct. When the signature uses both, its generated `_as_const` helper narrows a writable child to a readonly view with the same selection.

A generated `_set_` accessor updates an eligible rebindable link through a writable parent. It resolves the parent afresh and writes the selected target’s owner-relative offset at the parent’s pointer width. It returns 1 on a completed write. A foreign-owner target or absence returns 0 and preserves the field. A required link takes a present child. A nullable link accepts absence from a valid view under the same owner. A readonly target cannot supply a writable link.

The [Linux observer](../../workloads/level-2/native-catalog-record-loans-observer.c) keeps original and replacement sheets live across a callback that can move the backing and replace the selected row. C rebinds the original row’s link after the callback. A getter then sees the replacement while the earlier child view still resolves to the original sheet. The linked workload exercises both pointer-width orders, refused growth, abrupt cleanup and a foreign target with the same width and offset. This profile covers regional word records with required or nullable links to fixed word records, including fixed required slots. Fixed nullable slot declarations and additional record layouts remain rollout work in the checked booter.

The [lexical catalog workload](../../workloads/level-2/native-lexical-catalog-loans.cod) places a row and the sheets named by its links in the same scope's backed span. The generated view carries `COD_NATIVE_STORAGE_LEXICAL`, the live span controller, and the original byte offset. Its pointer-width query reads the span's default 32-bit format. The same call can also lend a RAM row with either width. The [observer](../../workloads/level-2/native-lexical-catalog-loans-observer.c) reads the original lexical row and sheet again after a callback grows the span. It changes the row's link to the replacement, edits the previously selected sheet through its own loan, and checks the results in CoD. Refused growth and abrupt completion retain their ordinary behavior.

The [saved catalog workload](../../workloads/level-2/native-saved-catalog-loans.cod) calls one C provider before publishing a private DBMR builder and after reopening the file. The generated `_region_kind` query on each row or selected sheet reports its actual backing as `COD_NATIVE_REGION_RAM`, `COD_NATIVE_REGION_DBMR_BUILDER` or `COD_NATIVE_REGION_DBMR_READER`. All three use the existing region-offset resolver. The query describes the backing of the view’s actual owner. The checked reference declaration and field qualifiers determine which reads and writes the generated view exposes. The reopened catalog lends a readonly view. C reads it alongside a RAM catalog whose backing moves or refuses growth. The linked observer checks both width orders and the release of both owners after the callback.

The [catalog rows report](../../workloads/level-2/native-saved-catalog-rows.cod) lends a readonly row with a required link to a named `UInt64` array indexed by `UInt64`. Its generated field getter resolves the row and selects the array once. It reads the edge at the actual owner's pointer width and builds the ordinary readonly array view from the two `UInt64` header words and the payload offset. The view keeps the same owner and loan lifetime, including for a present empty array whose payload begins at the end of the backing. After reentry, `_data` resolves the saved selection again. The [linked observer](../../workloads/level-2/native-saved-catalog-rows-observer.c) checks that a retained view sees the original rows after a live catalog moves and rebinds the field, while a fresh getter sees the replacement. It also checks both width orders, refused growth, empty arrays and cleanup during an outward return.

A simple independent value parameter carries the value alone under its declared C representation. This applies to scalars and the already admitted recursively bits-only by-value `data "C"` records. The target ABI determines how to pass such a record. For example, [`write_source_reports`](../cod/NativeDiagnostics.cod) takes `rows` as a readonly loan and `used:UInt64` as a count. C can copy or change its local count without affecting the caller. Even if the count came from a backed field, passing its value needs no owner word, addressable copy or object view. A formal that borrows the count’s place instead preserves its identity and access under the loan rules. The backend and target ABI may use registers or stack slots for simple values. Use opportunities already apparent during lowering when they benefit the workload. Machine placement is an implementation choice. [Lexical storage and graph fields](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/RegionalAndLexicalStorageRefactor.md#backed-graph-pointer-layout)

### Passing a location to C

When CoD conveys a location in CoD-managed storage to C, the C-facing interface carries its **byte offset from the actual target owner's backing base**, including for a leaf call. This applies equally to an ordinary argument and a location delivered by an admitted callback or result. Supply the live owner context with the offset or share it through the checked call. Preserve the selected extent, element layout, access and loan lifetime. For an in-bounds access the byte address is the owner’s **current backing base + the supplied offset**. The owner context identifies that base each time resolution is required. A C provider can resolve once for an uninterrupted loop. After reentry it resolves again under the [callback rule](#regional-loans-across-callbacks).

For example, the two bytes of a regional `Sample` start at owner offset 24. Lending just its second byte supplies offset 25 and extent 1. A stored edge at offset 64 contains the unsigned target offset 24. Load it at the owner’s `ptr_bits` width and select the requested byte. Preserve the full offset when forwarding it. The stored width sets no public C descriptor layout. If a lexical binding holds the reference, use the owner of the selected bytes. The binding slot, owner control record and array header have their own addresses. Derive the offset from the checked backing and selection. Subtracting pointers to independent C allocations cannot establish one. Selection and any index expression run once before later argument effects. An address-taken lexical target must have a valid offset in its actual owner's backing when exposed this way. Preserve the same target for every alias, including writes through C.

At this interface, offset zero can describe a present location when the loan contract admits it. The graph’s magic prefix places all addressable CoD fields at positive offsets. A nullable loan carries presence independently. A present zero-length range permits no dereference, including at the end of the selected span. Derive subranges within the original loan, with checked byte arithmetic for element stride, length and end, and verify alignment for the requested access. Equal offsets in distinct owners identify distinct locations. The offset does not confer access to neighboring bytes or allocation authority. The generator may share owner evidence and derive static layout from the signature. Both generators and the C provider must agree on the offset and its interpretation.

An opaque native `handle` crosses under its declared CType. C interprets its payload. CoD forwards the selected payload unchanged, with the actual owner witness required for a borrowed handle, and enforces the declared ownership and cleanup. A [native CString conversion](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/Utf8Strings.md#borrowing-text-for-a-c-call) supplies the string value through its declared C representation. Independent scalar values, native resource tokens and C-owned converted text do not identify a location in a CoD backing.

### Native C as a virtual owner

Native C acts as a virtual owner for addressing native storage in the current process. Its locator is an **absolute C pointer**. In the owner-base model its origin is conceptually zero. Preserve the native pointer and its association with the selected allocation. This convention needs no pointer-to-integer conversion, arithmetic on a null pointer, or common allocation for the objects a native resource owns. The declared resource and supplying activation still establish the actual owner and duration of each loan. A native address alone grants no access, allocation or disposal authority. The intrinsic owner written `in handle` exposes no allocation permission or `reuser` root. A writable target lent by C still allows the writes specified by the checked loan. Ordinary CoD can deliberately acquire a whole allocation in the separate `crt` owner under the [manual heap contract](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/ConstructionAndAcquisition.md#manual-heap-placement-in-crt). Its location uses the native absolute pointer, and the author may release the whole allocation through `crt.reuser`. A pointer received under a C loan still requires the original lender’s authority.

A declaration that reads one borrowed native buffer can use the intrinsic directly.

```cod
func "C" source_length(ref bytes:const SourceBytes in handle) -> UInt64;
```

Both compilers link this form for a readonly native byte array and forward a readonly numeric record under the same spelling. The provider receives the selected absolute address and its actual owner witness. Opaque handles passed in separate `in handle` parameters can supply separate lenders.

The caller must have a live loan for the selected bytes. When several arguments must come from the same revision, express that relationship with a shared owner role. In [`source_use`](../cod/NativeSourceUse.cod) a single live `SourceRevision` lends the source bytes and line records as two ordinary readonly arrays in owner `S`. The [native provider](../native/source_use_provider.c) supplies and validates their separate buffers. When CoD forwards `lines[i]` to C as a reference, check the index against the loan and pass the native pointer to the selected record. Reading that record’s `first` member yields an ordinary byte position in the source text. That value indexes the separately lent bytes when the program uses it as an index. Forwarding the revision handle itself passes its opaque payload unchanged. For source text `a` followed by a newline and `β`, verify that the second record covers source bytes [2, 4), that the forwarded reference designates the original record, and that another revision’s loan cannot satisfy the same-owner requirement.

Use the owner of the **slot** to find the slot, then interpret its contents according to their declared type and target owner. A lexical slot can hold a native reference. A callback can also forward a CoD regional loan through C and back. That loan keeps the regional owner and byte offset through the round trip. Resolving it for a C read preserves its CoD origin. Reads, writes, identity, nullability, same-owner storage constraints and scope exit follow the ordinary CoD rules. An admitted write through a native borrow updates the original allocation. Rebinding a writable CoD slot changes that slot’s selection. A native provider lending its own address must keep that allocation valid for the promised interval. An expired loan stays expired if the address is later reused. The native address belongs to its process and cannot be persisted as a regional edge.

If the same C declaration admits a CoD-backed array and a native-backed array, the generated caller and provider must agree on the origin and interpretation of each selected argument. The element type and call direction alone cannot distinguish them. An existing checked owner context can carry this distinction. No fixed descriptor layout is prescribed.

### Regional loans across callbacks

C and CoD can call back into each other to arbitrary synchronous depth. For CoD-owned storage the enduring selection is the **actual live owner and the original target locator**, with the loan’s extent, access and required layout. An adapter may expose an opaque address for the owner’s control record that stays valid for the loan. That record can outlive a change of backing base. Its address grants neither ownership nor allocation permission. An implementation may instead share a scoped resolution context. The owner’s current backing base, a pointer to an owner-holding variable, and an address inside the backing (even at offset zero) have different meanings.

Select the target once when evaluating the argument. Keep the selection across later argument evaluation. Resolve its address for immediate C use after those arguments have been prepared. Finish using every derived pointer before any direct or indirect call back into CoD, or any native operation that can relocate or invalidate the target. This includes an interior pointer, a cached base, an iterator and a one-past-end pointer. Save indices or subranges relative to the original selection when C needs a position again. On resumption, resolve from that frame’s still-live loan before the next payload access. Apply the rule even if the callback was readonly, growth was refused or resolution yields exactly the same bits. A native helper that simply reads a bounded range without reentry or invalidation can use one resolved address for its loop.

| Nested `Sample` call | What each C activation can use |
| --- | --- |
| CoD lends two bytes to outer C, which reads 17 and calls CoD | Outer C keeps its loan for the selected two bytes and the index it plans to read next. Its raw access ends before the call. |
| CoD lends the second byte to inner C, which also calls CoD | Inner C keeps its own one-byte selection. The innermost callback grows the original owner through another role and rebinds the selection slot to a new tail. Both C activations are suspended. |
| Control returns normally through inner C and then outer C | Each resolves its own original selection before reading. Inner C sees 31. Outer C sees the original two-byte span, including 31 at index one. A subsequent write through an authorized alias is visible through the live loan. |
| A callback exits abruptly | Only a continuation that actually runs can access data. Cleanup in a still-live C loan resolves before access. End the loan as its supplying activation unwinds. Deliver the resulting completion under the ordinary cleanup and replacement rules. |

Passing an interior pointer back as callback user data does not renew its validity. Forward the scoped loan and subrange if the next activation needs that selection. Each activation can share an owner context while retaining its own selection and permissions. Two owners can contain a target at the same offset. Several loans in one owner can select different subranges or have different permissions. A live owner alone cannot authorize use of an expired loan or revive an object displaced by destructive reuse. Apply ordinary lifetime and access rules before resolution. A change to the source variable alone leaves the earlier target selected. [Foreign adaptation and target identity](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/RegionalAndLexicalStorageRefactor.md#foreign-interfaces-adapt-to-cod-semantics)

| Generated boundary | Evidence available in the inspected interface |
| --- | --- |
| CoD lends a borrowed native handle to C | The provider sees the opaque handle payload and its actual owner word. These identify the borrow under the handle’s native protocol. They supply no general way to resolve a regional subobject. |
| C enters CoD through a generated entry taking a native loan | The supplying activation and owner witness establish the inbound loan under its checked contract. This context belongs to that call direction. |
| CoD lends an ordinary array in a checked RAM region or lexical span to a C implementation | Both compilers pass the actual owner, byte offset and count through the generated view. The typed resolver obtains the base for immediate C access. The checked lexical span pattern covers `NativeCountsBorrow` and its forwarded owner. |
| CoD forwards a native `SourceRevision` line record to C | Both compilers can pass the native pointer to the original record with extent one and the supplying revision's owner witness. The linked booter workload selects the record inside the callback and reads the original UTF-8 bytes through a readonly CoD helper. |

The [seed view generator](../shared/native/provider_here.h), [booter view generator](../cod/providers/ProviderViews.cod) and [native entry loan generator](../shared/native/provider_call.h) show the separate representations. Several loans can share a resolution context if the adapter preserves each loan’s selected owner and subrange. The physical representation can then omit redundant owner words. The C view describes a call argument. A stored regional edge retains its own representation and a published DBMR retains its persistent layout.

Both compilers can pass a readonly regional array to a C operation that invokes a `here` callback with a native-owned offer. The linked booter callers resolve Sample before and after reentry for both local and imported provider declarations. A second booter case resolves offset 24 in two distinct owners and reads each original target. Both compilers preserve the supplier’s return on abrupt completion and release the handle and region once each.

The one-frame seed case grows through a forwarded owner role. The one-frame booter case captures a writable local region and keeps the captured array slots relative to that region. With either compiler, CoD rebinds the source slot to the new tail. C resolves the original bytes at offset 24 and reads 17 and 31 after the move and after a handled refusal. The booter also reads the original byte through a captured CoD alias after movement. Its abrupt-exit case resolves the loan during C cleanup while the owner is still live.

Both compilers generate a one-element view for a readonly indexed `UInt8` loan in a mixed `here` call. The booter resolves byte 31 at offset 25 after a move and after a handled refusal. Index bounds are checked before C enters.

Both compilers link the two-frame `Sample` workload through ordinary calls between the generated callbacks. A rebindable regional field selects the outer two-byte loan and the inner one-byte loan. The innermost callback grows the region through a forwarded owner and rebinds the field while both C frames are suspended. Each C frame resolves its original subrange after movement, handled refusal, and an abrupt throw. The supplier observes the updated field on success, and the two handles release in reverse acquisition order before the region releases.

The ordinary CoD calls carry the borrowed record selection and its actual placement view together. The callee resolves the record with its checked extent before access. Local and imported calls preserve the original record across later argument evaluation, and a prepared field destination survives an allocating right-hand side. Rebinding an ordinary record parameter changes its callee-local selection. The indexed byte loan also preserves its original array when evaluation of the index grows the backing and rebinds the field.

The seed and checked booter also link the two C calls with their callback literals written directly inside one another. Each invocation has a private descriptor. An intervening callback forwards the original binding slot and actual owner for a use in the nested body. The checked path currently carries ready slots through this relay. It diagnoses a capture that requires additional initialization evidence across outlined invocations.

For `Backing { id:UInt64 }`, C receives offsets 40 and 41 with counts two and one at both pointer widths. The provider resolves the two original selections after the innermost callback moves the backing and rebinds the original slot. A handled refusal keeps the original selection live. Success gives 11, refusal gives 17, and the inner single-brace return reaches the original supplier with 41 after both C frames finish. A nested break completes the call that received its group, so the outer callback can resume and provide its own feedback. An outer full-scope body supplies its own return destination. The inner group can return from that body while the original supplier continues. Cleanup releases the inner handle, the outer handle and the region in that order. [P-853 owner format](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/RegionalAndLexicalStorageRefactor.md#backed-graph-pointer-layout)

The inner callback can also pass the captured regional array selection to a local or imported CoD helper with an ordinary `ref var` formal. The helper receives the original slot and the checked actual target owner. Two such formals forwarding the same slot observe one another's rebinds. The helper can reserve in that owner and update the original slot. A failure before the rebind preserves the selection, and a failure after the rebind leaves the completed update visible. An ordinary loan prepared before the update still selects its original array. The two native frames independently resolve their original byte ranges after the helper and callback return.

On the Linux span backend, a mixed callback can also lend a scalar array from the supplier's lexical span. The array and a later reservation through the helper's owner role share that span. The captured slot stays in the original activation. Both compilers give C the lexical owner witness with a byte offset, including for a present empty range. The two-frame lexical Sample test sees offsets 32 and 33 with counts two and one. After a real move or refused growth, each C frame resolves its original range. The supplier releases the span after both handles drain. The linked helper uses a checked private placement shared by its admitted entries.

Both compilers generate a whole-array round trip for one readonly named
array of `UInt8` or `UInt64` backed by an ordinary region or a Linux lexical
span. Its callback formal and matching outbound operand name the same owner
role. The native handle names a separate lender role. The provider can pass
the outbound typed view back to the callback. The generated adapter matches
the offered storage kind, actual owner, payload offset, count and native base
against the view prepared for this invocation, then applies ordinary provider
validation. A present empty array keeps its header and reports zero length.
A mismatched offer fails before entering the CoD body.

The received borrow keeps the original array header locator under the actual
owner. The outer callback lends `returned[1]` to the inner C frame and reads
the original value 31 again after the inner callback moves the backing and
rebinds the supplier's slot. CoD resolves the header in its current backing on
each reached use. Any allocation during reentry uses the supplier's separately
checked owner capability. The lexical workload captures that capability from
its original supplier. General CoD-backed callback offers, including other
selections within the same owner, remain outside this bootstrap profile.

The [regional workload](../../workloads/level-2/native-region-roundtrip.cod) uses both
pointer widths. The [lexical workload](../../workloads/level-2/native-lexical-array-roundtrip.cod)
uses the default scope format. Link either generated provider and object with
the shared [Linux observer](../../workloads/level-2/native-region-roundtrip-observer.c) and
runtime. The observer uses linker wraps for `mremap`,
`cod_lang_region_acquire_growable`, `cod_lang_region_release`,
`cod_lang_lexical_span_reserve` and `cod_lang_lexical_span_release`. Run the
lexical executable with the argument `lexical`. Both runs check relocation,
refusal, distinct offers, present-empty views and cleanup during an outward
return.

The [one-frame word report](../../workloads/level-2/native-lexical-word-roundtrip.cod)
uses the same callback contract for `UInt64` elements. Declaration checking
recognizes the lexical owner even when it needs no regional construction
metadata. The [observer](../../workloads/level-2/native-lexical-word-roundtrip-observer.c)
links with the runtime and `--wrap=mremap`, and reads the original values
4294967313 and 4294967327 after CoD grows the same span.

The instrumented one-callback comparator supplied the owner and locator in its test provider. C resolved original offset 24 and read 17 and 31 after a callback moved the backing and rebound the source slot. After a handled growth refusal it read the same bytes at the old base.

For production acceptance, run the two suspended C frames in the table above. Check each original subrange after actual movement and after a handled refusal, equal offsets in different owners, and the cleanups reached on abrupt exit. A crossing that cannot express the loan must be diagnosed before unsafe code executes. Pinning that suppresses legal growth, a fabricated failure or a hidden snapshot would change the program’s behavior.

### Ordinary native Boolean results

An ordinary C-linked operation can declare an independent `bool` result. The [path provider](../native/path_provider.c) tests whether the selected owner holds a canonical path. In [`path_key`](../cod/NativeSource.cod), an unprepared owner follows the existing checked failure path.

```cod
func "C" path_ready(handle prepared:PathOwner in P) -> bool where {const owner P};

# Inside path_key
if (!path_ready(prepared)) {
    throw PathNotReadyException { status <- 1u64; }
}
```

The generated C header names the byte used for an ordinary Boolean result. It uses the exact-width integer type from `<stdint.h>`.

```c
typedef uint8_t COD_BOOL;

cod_native_status cod_native_path_ready_impl(cod_native_PathOwner_borrow loan,
                                            COD_BOOL *result);
```

A successful provider writes `0` for false or `1` for true. The generated adapter checks transport status first and validates the full result byte before publishing it. A successful transport carrying any value from 2 through 255 returns `COD_NATIVE_BOUNDARY_ERROR` from the adapter. A failing transport leaves the caller’s result untouched even if the provider wrote its temporary. These failures follow the existing native boundary error path. Only a successfully delivered false can take the not-ready branch. A C-callable CoD entry returning `bool` writes the same canonical byte on success. The CoD signature retains `bool` through module selection and call checking. A declared `u8` result continues to carry all 256 values.

### Ordinary native u64 results

A synchronous bodyless C-linked callable with ordinary inputs may declare an independent `u64` result. Both frontends retain the result width when checking, publishing and importing the signature. Both generators emit a `uint64_t` output place in the provider contract. The native transport status stays separate; generated callers load the output only on successful transport. All 64 bits are ordinary values. For `prepare_root` and `prepare_candidate_path`, zero denotes successful preparation and a nonzero value carries the private POSIX errno.

Verify generated header and stub parity, a real ordinary call returning zero, a value above 255 and a high-bit or maximum `u64`, and the existing transport-failure path. Check that ordinary `u8`, enum and void calls retain their generated contracts. The established C-entry and native `here` profiles retain their existing checks. The [canonical-key loan](ModuleGraph.md#first-edge-implementation) keeps matching `CompilerStatus` callback feedback and provider result, including protected completion.

## Native handles and C records

A fieldless `handle type` declaration identifies a nominal native resource type. Its public identity carries the associated constructor contracts through module selection, including a renamed re-export. Declare a C-layout record with fields as `data "C" Record { ... }`. Each native handle payload is an opaque 64-bit word. CoD declares each constructor's parameters under the bits-or-handle rule. Generate C stubs for declared constructors and a disposal hook for CoD-owned resources. Handwritten C implements the resource operations.

For the swarm-independent handles supported by the booter, the following rules apply.

- `make own handle SomeCType(...)` acquires an `own handle`. A lexical owning variable or a [scoped effect installation](#owning-native-handle-effects) holds the release obligation. At the owning scope’s exit, CoD releases the resource it still owns through the generated destructor stub. An owning handle cannot be a field.
- `make handle View(...) in oh` constructs a borrow under the actual live owner `oh` of the CType declared by `View`. The borrow carries no independent destruction responsibility. When creating the borrow also creates a native child requiring disposal, the provider attaches the child to `oh` before publishing the loan. The provider preserves the child's native dependencies for the duration of that loan.
- A borrowed `handle in oh` crossing from CoD to C carries both opaque 64-bit words, one for its own payload and one for `oh`. They supply the native context even when a signature has no separate owner argument. The checked reference to the actual owner instance supplies the lifetime relationship. The words convey no proof of liveness or release authority.
- Nonempty by-value `data "C"` records are recursively bits-only, including nested records. Borrowed handles can travel as explicit locals, arguments and results with their owner obligations. Native aggregates holding handles stay in C behind a typed handle. Native resources and their handle payloads are process-local.

The lexical storage lifetime, the actual resource owner and the dependencies of any native child remain distinct. A failed acquisition must unwind partial native resources without leaving a live owner or borrow for the caller. In the [first host contract](#declarations-and-the-first-host-call), the disposal hook returns `void` and releases the resource once. Operations promising output report failure while the owner is live. For example, the provider publisher checks both staging-file closes before publishing the pair. A future provider that needs to raise an error from implicit disposal requires a separate decision. [Provider output](../native/provider_output.c)

### Native handle disposal

Every native handle disposal hook must keep control in native code until it returns. The provider must uphold this rule through the functions it calls, including a library close routine that invokes user callbacks. Invoking a CoD entry or a lent CoD callback during disposal violates the provider contract. Ordinary native operations retain the callback permissions of their declared interface.

Use `defer init(res_var)()` for cleanup written in CoD. At registration, `init(res_var)` runs and returns the callable to save. At scope exit, the final `()` invokes that callable. If the owning handle was acquired earlier in the same scope and is still held there, reverse registration order runs the CoD action while the handle is live, then runs native disposal. If initialization fails, that call registers no action. If the registered CoD cleanup throws, D-17 processes the failure and continues draining earlier releases. [Deferred work and explicit scopes](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/ExceptionControl.md#deferred-work-and-explicit-scopes)

### Declaring and borrowing native handles

`handle type S;` declares a nominal resource type. CoD constructs an owning instance with `make own handle S(...)`. For `handle type T in S;`, CoD constructs a borrow with `make handle T(...) in s` under a live actual owner of type S. The opposite construction in either case rejects. A declaration alone supplies no constructor. Lending an existing owner to a handle formal and receiving a native loan at a C entry create no new owning instance. Here `LLVMSession` is a nominal type. At the use site, `session` is one live instance. Ordinary module lookup resolves the type identities. A dependent declaration such as `handle type ModuleView in LLVMSession` requires a nominal parent CType. Writing `handle type ModuleView in handle` selects the intrinsic owner and fails that requirement.

```cod
handle type LLVMSession;
handle type ModuleView in LLVMSession;
func "C" ModuleView(val index:u64);
func "C" inspect_module(handle view:ModuleView in O) where {const owner O};

# Inside a caller with a live binding declared as own handle session:LLVMSession:
inspect_module(make handle ModuleView(0u64) in session);
```

The constructor takes its written arguments and receives the selected owner through `in session`. Check its declared owner CType, actual binding, access and lifetime before lending. The provider attaches any newly acquired disposable child to that instance before publishing the borrow. A borrow-only CType cannot be acquired with `make own handle` or used as an owning CType for another declaration. Its borrow carries no destructor obligation. A fieldless owner CType can itself be borrowed. For example, `source_use(src)` passes the same owned `SourceRevision` to the ordinary `handle revision:SourceRevision in S` parameter and binds S to its actual owner. The caller keeps the release obligation.

A borrowed native handle’s C representation supplies its own opaque payload and the actual owner's opaque word. Inside CoD, several borrows may share one checked owner binding, and the compiler may materialize the owner word at the crossing. Locals, forwarding calls, results and synchronous `here` bodies preserve the binding selected when the borrow arose, while the selected owner remains live. Replacing a holder cannot retarget an earlier borrow. Selecting between two views of one session is valid. Selecting between views of two independent sessions into one result requires proof of a single actual owner under the [ordinary owner rules](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/RegionalOwnership.md#pointer-variables-and-owner-generic-parameters). A matching CType or equal machine words cannot supply that proof.

The launcher can use ordinary fieldless CTypes for the owners of foreign-supplied borrows.

```cod
handle type PathOwner;
handle type Path in PathOwner;
handle type LauncherDiagnostics;
handle type DiagnosticDestination in LauncherDiagnostics;
```

The launcher supplies a ready path and keeps its backing live during this invocation. The OS path provider can also stage a child path under a separately acquired instance of the same nominal CType, as specified in the [dependency-edge design](ModuleGraph.md#first-dependency-edge). In the [launcher entry](../cod/__main__.cod), the input `Path in A` constrains A to `PathOwner`. The launcher can also lend the [bounded output filename](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/Utf8Strings.md#borrowing-text-for-a-c-call) under that same actual A. It supplies a separate writable record owner D. The diagnostic parameter constrains D to `LauncherDiagnostics`. The generated adapter binds the incoming owner evidence for A and D separately and checks agreement for the two uses of A. The native caller supplies truthful typed provenance and valid backing and keeps both loans live through the synchronous call. The boundary words alone cannot authenticate arbitrary C input. Merely naming an owner CType grants no constructor, allocation or disposal permission. The entry borrows both owners. The launcher retains responsibility for their storage. A host payload may differ from its owner word, as it does for a path; equality for the current diagnostic record is a private provider convention.

### Swarm-qualified owning handles

In the planned production compiler, `handle type H within(s)` constrains every owning acquisition of `H` to a live swarm of the declared type. Successful acquisition makes that actual swarm responsible for release. It can invoke the native destructor to discharge the obligation. Both normal and exceptional cleanup use that single release obligation. Borrowing the handle adds no destructor. If construction fails, the provider rolls back its partial acquisition and the swarm has no published handle to release. [Swarm type and instance at construction](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/ActorChannels.md#swarm-bound-handle-types)

The qualifier applies to the nominal handle declaration. A constructor parameter such as `handle within:Database` specifies which native parent must survive the child’s destruction. The swarm qualifier supplies no evidence for that separate lifetime requirement.

### Dependent owning handle construction

```cod
handle type Database;
handle type Transaction;
handle type Cursor;
handle type CachedPage in Database;

func "C" Database();
func "C" Transaction(handle within:Database);
func "C" Cursor(handle within:Transaction);
func "C" CachedPage(val index:u64);

proc scan() -> void {
    own handle db:Database <- make own handle Database();
    own handle tx:Transaction <- make own handle Transaction(db);
    own handle cursor:Cursor <- make own handle Cursor(tx);
    return;
}
```

The `within` contract borrows the selected container through destruction of the newly acquired resource. The caller retains responsibility for `db`. Each successful owning construction establishes its own release obligation. Both a normal return and an escaping exception after all three acquisitions release cursor, transaction, then database. During each child destructor its specific parent is still live. If cursor construction fails, C unwinds the acquired prefix of that construction before reporting the declared failure. CoD schedules no cursor destructor. The live transaction and database follow their own scope exits, including when the failure is caught inside their scope.

Check this relationship against the selected constructor signature and the actual parent instance. A second live database of the same type cannot keep this transaction alive. A borrow supplied by a helper or synchronous `here` invocation can serve as the parent when its proved loan covers child destruction. Reject any escape, replacement or consumption that could destroy the parent first. Ordinary parent borrowing continues while the child is live, subject to access and provider operation contracts. Lexically nested owning locals can use their existing cleanup registrations. The ordering rule and static checks do not require a process-wide resource registry.

In the constructor form `func "C" S(handle within:C);`, the indicated parameter borrows the actual container through destruction of S. The call passes the existing `c` to `make own handle S(c)` as a borrow. The named constructor contract supplies the lifetime check at the call site, including across module boundaries. Native access still follows the declared capabilities. Publication preserves that role for the selected constructor. An ordinary handle argument can be needed only during acquisition. For instance, the [source file provider](../native/source_provider.c) borrows a `Path` only while opening the file. CoD keeps that file owner through the read and releases it before publishing the independent byte and line buffers of the source revision. If S requires a parent, every construction path for S must provide one. The first native profile already admits one constructor declaration per CType.

**Who releases a swarm-independent handle.** Only a successful `make own handle` establishes a CoD handle cleanup. Each cleanup scope runs its live owning handle destructors exactly once in reverse order of successful acquisition. Each enclosing owner survives the complete destruction of its dependent resources. New bindings of existing borrows, ordinary handle arguments, native entry loans and `make handle ... in owner` establish no CoD destructor. A generated owning destructor can call the C provider, which releases its own attached resources. A constructor that returns a view of existing storage may have nothing new to dispose.

```cod
own handle db:Database <- make own handle Database();
{{
    own handle tx:Transaction <- make own handle Transaction(db);
    handle page:CachedPage in db = make handle CachedPage(0u64) in db;
}};  # CoD destroys tx. The page binding goes out of scope.
# If the provider attached page backing to db, it still belongs to db.
```

For two owning transactions acquired against the same database and drained together, the second transaction is destroyed first. If a later acquisition fails, only previously published owning handles appear in that scope's cleanup. Verify both normal and exceptional exits and observe the C provider's cleanup of attached backing separately from CoD's owning destructor calls.

The seed and booter migration replaces fieldless `data "C"` declarations in both parsers, checked module interfaces, real booter sources and fixtures. Keep the nonempty bits-record grammar and its layout checks. A generated stub can accept the same borrowed handle words for the `within` argument. The additional requirement is proving the parent loan lasts through destruction.

### Borrowed handle locals and results

```cod
proc forward(handle input:ModuleView in O) -> handle ModuleView in O
    where {const owner O} {
    handle view:ModuleView in O = input;
    return view;
}

# Inside a caller with a live session:
handle first:ModuleView = make handle ModuleView(0u64) in session;
handle observed:ModuleView in session = forward(first);
```

In a lexical declaration, `=` binds the borrow produced by the initializer. Omitting `in O` infers its single proven actual owner. Writing `in O` checks the initializer against an owner already in scope. Either spelling also checks the nominal handle CType, access and lifetime. Initializing from another local gives the new binding the same selected borrow. Dropping either local leaves responsibility for the native child with the session.

For an ordinary CoD callable, `-> handle T in O` ties the result to an actual owner established by an input. Each returning path must establish T and O and respect all access and loan-duration restrictions through cleanup and delivery to the caller. Returning an input through a lexical local is valid. Returning a child of a session acquired by the callee rejects when that session ends at return. A callback-confined borrow cannot escape its loan merely because its resource owner survives. Forwarding a readonly capability cannot authorize a writable native operation. Check both native words when a consumer passes the result on to C.

A mutable borrowed-handle local may be rebound after initialization. In `view = other`, both borrows must have the same nominal handle type and the compiler must prove the same live **owner instance** established for `view` at initialization. This also applies when the initializer inferred the owner. The assignment selects the new payload for subsequent reads of `view`. Every successful `make handle T(...) in session` remains valid under that live session, including after its original local is rebound.

```cod
# Inside a caller with a live owning LLVMSession named session
handle view:ModuleView in session = make handle ModuleView(0u64) in session
handle saved:ModuleView = view
handle other:ModuleView = make handle ModuleView(1u64) in session
view = other
inspect_module(view)   # Module 1
inspect_module(saved)  # Module 0
```

The provider retains responsibility for any child resources attached to the session. Rebinding registers no destructor and releases neither child. If the RHS fails before assignment, the local retains its previous selection. A borrow from a second live `LLVMSession` cannot replace `view`. The local’s binding mutability, the selected handle’s access and any shorter loan duration are checked independently. In particular, assigning a callback-confined borrow cannot make it usable after the callback returns.

Verify the two observed payloads under the same native owner, preservation of the old selection on a failed RHS, rejection of a second session of the same CType, and release of each attached disposable child once at owner cleanup.

### Owning native handle effects

Declare a symbol with an ownable nominal handle type. The following uses the booter’s existing LLVM constructor and verification operation.

```cod
# NativeLLVM.cod
export symbol @llvmSession :own handle LLVMSession;

# ObjectCompiler.cod
symbol from "./NativeLLVM.cod" @llvmSession;
using "./NativeLLVM.cod" { LLVMSession, LLVMOpenException, llvm_verify };

proc verify_active() -> UInt8 {
    return llvm_verify(@llvmSession);
}
proc verify_new_session() -> UInt8 throws LLVMOpenException {
    effect @llvmSession <- make own handle LLVMSession();
    return verify_active();
}
```

The exported declaration publishes one typed identity. A separate `symbol @llvmSession :own handle LLVMSession;` followed by `export var @llvmSession` publishes the same typed variable resource. Selecting its identity with `symbol from` requires no live session. Direct procedure calls can use the current installation across any number of calls. Every reachable use must have a live binding under the ordinary symbolic call-path rules. A func cannot read the symbol. Declaring an owning symbol of a borrow-only type rejects.

Evaluate the constructor against the preceding bindings. A successful installation transfers its one release obligation to the installing effect scope. The effect expression has type `void`. If acquisition fails, C cleans its acquired prefix before the declared exception propagates. This installs nothing, schedules no destructor for the failed acquisition and leaves any preceding session available. A native handle argument such as `llvm_verify(@llvmSession)` borrows the selected instance with its existing access and actual-owner word. Reading, selecting, forwarding or replaying a binding confers no ownership. In particular, `effect @other <- @llvmSession;` cannot extract the session.

Each successful shadow owns its own acquisition. On normal or exceptional exit restore the preceding binding (or its absence) and release exactly the resources owned by the exiting scope. A borrow selected under the outer installation continues to name the outer instance while it is hidden. For `make own handle Child(@llvmSession)` with a `within` parameter, the selected session must live through the child's destructor. Reinstalling the same symbol with another session cannot satisfy that obligation. Owning children and parents drained together follow reverse successful acquisition order. Native views attached by the provider follow its disposal contract.

Deferred calls follow [argument preparation and scope exit](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/ExceptionControl.md#deferred-work-and-explicit-scopes). For example, `defer llvm_verify(@llvmSession);` prepares a borrow of the session visible at registration. In `defer { verify_active(); }`, the procedure looks up the session when the block executes. An admitted use during cleanup must run with its selected owner still live. An iteration-owned session expires at iteration exit, so a prepared borrow of it in the enclosing callable’s defer list rejects. An explicit `{{ ... }}` inside the iteration can own both the installation and the deferred call.

**Acceptance in seed and booter**

- Exercise identity-only selection across modules, a direct intermediate procedure with no session parameter, and the existing native loan words. Reject a demanded path with no installation, a wrong handle type, extraction and an escaping borrow.
- Exercise nested sessions A and B of the same CType on normal return and exceptional exit. Observe B during the inner call, a deferred use of B before its destruction, and A on resumption in the outer scope. A failed inner constructor rolls back before its typed catch, preserves A and registers zero B destructors.
- Check a dependent owning child under the selected session, child destruction with that parent still live, and one destructor per successful owning acquisition. Cover prepared versus delayed lookup and the rejected iteration loan.
- Install the checked effect in the real [object writer](../cod/ObjectCompiler.cod) and use it across a CoD procedure call. Keep LLVM construction, verification, emission, and the existing `LLVMOpenException` reporting observable. The C-facing operations continue to take explicit borrows.

This scope covers fresh owning construction in a procedure’s dynamic effect scope. It adds no native-handle field storage, general consuming handle parameter, TLS disposal ABI or fallible-destructor policy.

### LLVM session ownership

The LLVM binding acquires one scoped owning handle per session. The object writer can install it under the published session symbol. Owner-bound typed borrows cover its views. The generated destructor stub releases a successfully acquired session. C releases any acquired resources before reporting construction failure, while it still owns the acquired prefix. Release the builder, module and context in that order as applicable. CoD invokes verification and emission explicitly while the session is live. Ordinary `defer` and `init` retain their language contracts for other work.

<a id="first-declaration-profile-for-review"></a>

### First declaration profile

The first generated boundary serves the indexed source, scratch and LLVM operations. The following table identifies the owners each operation has to preserve.

| Operation group | First-booter contract |
| --- | --- |
| C entry and paths | The launcher lends the input path handle and the bounded UTF-8 output filename under its live activation. The source constructor reads the input path while its loan is valid. The object writer asserts the output text as `CString` for the native emission operation. The CoD driver returns its ordinary compilation status. The booter borrows its builtin table through a scoped catalog operation. The launcher supplies independent diagnostic storage. See [catalog and rejection reporting](#builtin-catalog-and-rejection-reporting). |
| Indexed source revision | CoD acquires a source revision as an owned CType. A synchronous use lends read-only bytes and the completed line index under one actual revision owner. CoD resolves a rejected byte position while that owner remains live. Tokens retain revision-relative half-open byte spans. An unsuccessful acquisition produces no lend. |
| In-memory working region | CoD computes checked token, syntax and command capacities. CoD owns the [module workspace and typed initialization](ModuleGraph.md#owners-across-a-visit). The C region service supplies raw backing. The native scratch fixture separately exercises a bounded loan of initialized writable arrays. |
| LLVM session | Apply the [confirmed session lifecycle](#llvm-session-ownership). LLVM borrows checked command ranges under their actual owner. In the module graph the compilation retains those ranges through emission after individual revisions close. |

### Declarations and the first host call

**Direction of a checked declaration.** For both `func "C"` and `proc "C"`, a bodyless declaration selects a C-provided operation and a declaration with a CoD body defines an entry callable through its generated adapter. The entry must meet the declared callable kind and the checked requirements of its CoD body. Ordinary module lookup resolves the declaration and signature, and the generator diagnoses conflicting definitions of the same boundary identity. An unmarked CoD declaration or module export alone has no C linkage. A bodyless constructor named for a `handle type` declares its admitted arguments and failures. The generator also emits one disposal hook per owning CType for the provider to implement.

For a directly selected local synchronous C procedure with independent scalar inputs and result, the prepared signature supplies the ordinary scalar compatibility checks in all three booter commands. Prepare actuals once in written order and use permitted widening at the actual. A failed operand skips native entry. A fixed ordinary defer can discard the scalar result while retaining the actuals prepared at registration.

The booter object command emits a bridge for a checked C entry with independent scalar inputs or borrowed handles and immutable text. It delivers a scalar or nominal enum result after the private CoD activation finishes cleanup. The generated adapter still validates loans and enum values and owns any text snapshot. Entries in one artifact share thread-local crossing state, so reentry preserves the outer execution's exception history. An escaping failure takes the terminal diagnostic path. An entry-only artifact can link to the native launcher's main, and an entry with ordinary top-level execution still provides a CoD main.

```cod
handle type PathOwner;
handle type Path in PathOwner;
handle type SourceRevision;
data SourceOpenException <: Exception { os_error:u64 }

func "C" SourceRevision(handle path:Path in A) throws SourceOpenException
    where {const owner A};

func "C" source_use(
    here work(ref bytes:const SourceBytes in S, ref lines:const SourceLines in S) -> u8,
    handle revision:SourceRevision in S
) -> u8 where {const owner S};

proc "C" compile_cli(handle path:Path in A, output:const String in A) -> u8
    where {const owner A} {
    try {
        own handle src:SourceRevision <- make own handle SourceRevision(path);
        return source_use(src) (bytes, lines) => {
            continue compile_revision(bytes, lines, output);
        };
    } catch (e:SourceOpenException) {
        return input_unavailable(e.os_error);
    }
}
```

**Constructor outcome.** Successful `make own handle SourceRevision(path)` publishes one lexical owner. On acquisition failure, the C provider saves any error data needed by the declared exception and releases each resource it has already acquired exactly once, in dependency-safe order. After rollback the generated boundary raises the constructor’s declared CoD exception. The failed construction publishes no handle or loan and schedules no destructor for the unpublished owner. A checked failure must be caught or covered by the caller’s `throws` contract. In the example, the catch chooses the ordinary CLI status.

The booter constructor lends the pending revision to its CoD line-index builder before returning a handle. The builder counts the immutable bytes and writes the line records through a separate writable loan. Successful construction makes the same two buffers available through the readonly `source_use` loan. Revision cleanup frees owned bytes or unmaps sealed backing. An index allocation failure follows the same cleanup path. [Source acquisition](ModuleGraph.md#acquiring-an-indexed-source-revision-in-cod)

For `SourceRevision`, derive the typed C failure interface in the generated provider stub from the checked `throws SourceOpenException` and `data SourceOpenException <: Exception { os_error:u64 }`. The handwritten provider preserves `os_error` before cleanup can change the OS error state, releases the acquired prefix in dependency-safe order, and returns the preserved value through that interface. The generated adapter then performs the equivalent of `throw SourceOpenException { os_error <- code; };`. The raised failure owns its CoD storage. The caller receives an ordinary typed catch and reads `e.os_error`.

Acceptance checks equivalent generated contracts from the seed and booter, failure after partial acquisition, exact rollback before the catch, and delivery of the original OS error even when cleanup changes the OS error state. Failed acquisition publishes no handle or loan and schedules no destructor. The generated transport is private to the two compilers. See [exception construction and ownership](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/ExceptionControl.md#make-exception-expressions).

The example assumes `input_unavailable` supplies the chosen status and `compile_revision` uses the source and output while their owners are live.

**Owner and loan.** The generated launcher entry associates its two `Path` arguments with the live activation supplying the path strings. Each borrow has its own payload and the same actual A. Keep the bounded bytes valid through the call. The source constructor may read them during acquisition. Retaining native input after return needs independently established backing and lifetime. The current source provider owns the acquired bytes and matching line index until the revision ends. Passing `src` to `source_use` borrows that owner without consuming it. Bind S once from that actual owner. The callback names the already bound S for both source arrays. It introduces no fresh owner. The adapter verifies that both ranges belong to the supplied revision as well as to S. Two revisions with identical contents or the same reused native address still lend different backing. A child handle held under S does not itself establish a new owner.

The native scratch interoperability fixture exercises nested loans. In that fixture, acquire scratch in a lexical holder. Its use operation lends initialized writable arrays under actual owner W. Acquire LLVM session L inside that callback. Pass the command array to construct as a readonly borrow in W, check `used <= len(commands)` and read only the initialized prefix. Finish verification and emission explicitly while L lives. On each exit, release L, end the scratch loan and release scratch, then end the source loan and release the revision. Here the native scratch provider supplies the storage and promises its validity across the nested calls. A reset, release or replacement that would invalidate it must be prevented before native disposal. The array views are confined to their loan even when the resource owner outlives the callback.

For example, these fragments show the command-array part of the scratch interface. The other workspace arrays have their own element types and the same W. The LLVM operation names L and W independently.

```cod
func "C" scratch_use(here work(ref rows:NativeCommands in W) -> u8,
                     handle scratch:Scratch in W) -> u8 where {owner W};

func "C" construct(handle session:LLVMSession in L,
                   ref rows:const NativeCommands in W, used:u64) -> u8
    where {owner L, const owner W};
```

**Generated first-host representation.** A separate C struct per borrowed CType contains `uint64_t payload` and `uint64_t owner`; preserve the two opaque words at the C boundary. The current first-host generator uses typed descriptors with a base pointer and an element count for native array loans. For example, a byte view has a `const uint8_t *`, a source-line view a pointer to const layout-checked rows, and a writable scratch view a pointer to writable rows. A generated call context may share the owner witness and active loan. For a CoD-managed location delivered to C, the target interface uses the [owner-base byte offset](#passing-a-location-to-c) even on first entry. It also supports [resolution after reentry](#regional-loans-across-callbacks). These descriptors are boundary machinery, never persisted CoD by-value records. Validate range and initialized length, count conversion and multiplication, layout and alignment, read/write permissions and the actual backing contract before exposing a CoD view. Allow valid empty ranges without dereferencing a base. C must attest to backing and stability where a generated check cannot infer them from an address.

For example, a generated source callback can receive both native-backed readonly arrays and one shared loan context. CoD interprets their locations under the [native C virtual owner](#native-c-as-a-virtual-owner). A separate native scratch callback can supply a writable command view in its own context. The opaque call context also identifies the live callback activation. The following are private header shapes.

```c
typedef struct { uint64_t payload, owner; } cod_path_borrow;
typedef struct { const uint8_t *base; size_t count; } cod_bytes_ro;
typedef struct { const cod_source_span *base; size_t count; } cod_lines_ro;
typedef struct { cod_llvm_command *base; size_t count; } cod_commands_rw;

typedef cod_here_u8_result (*cod_source_body)(
    cod_here_call *call, cod_bytes_ro bytes, cod_lines_ro lines);
```

A callback returning `u8` can deliver every value from 0 to 255. Give its C result a separate completion tag. Normal completion carries the typed feedback. An abrupt callback completion carries or refers to the original CoD completion, including its exception or lexical control destination. The provider stops invoking the callback, runs required cleanup and forwards that completion through the generated shim. A provider’s own operation status occupies its own typed path. Check ordinary feedback `255u8`, a provider failure and an escaping checked callback exception independently. Names, padding, calling convention and outcome carrier layout are private to the coordinated first-host generators. Compare their generated declarations and behavior on the same target.

The initial providers use a nonthrowing `void` disposal hook that releases each acquired resource exactly once. Report an actionable flush, verification or publication failure from an explicit operation while its owner is live. This suffices for the three workloads. A provider that can report failure only during implicit disposal would require a separate decision about exceptions during cleanup; this profile grants no silent loss of a promised result.

The proposed build starts with the existing seed, checks the declarations, generates the provider headers and stubs and compiles them with the separate native implementations and launcher. The seed emits the CoD driver and its C-callable boundary, and the build links them into the booter. Generation must not depend on first linking its providers. The concrete build graph requires separate configuration authorization.

### Builtin catalog and rejection reporting

The booter uses a scoped native `IntrinsicCatalog`. Its checked synchronous use operation lends the spelling bytes and export rows together. Both readonly views belong to the same actual catalog owner B for the duration of the callback. A row’s module and name spans index those exact bytes. Each span must satisfy `first <= past <= byte_count`. Seed and booter consume one canonical definition of spellings, kinds, identities and checkedness. The generated adapter validates both foreign views, and the object callback reads the original backing. `ModuleExports` uses the declared C element layout for both foreign loans and managed arrays. Managed rows can be writable under their ordinary owner and target permissions. [Builtin definitions](../shared/lang_intrinsic_catalog.h) · [CoD row layout](../cod/graph/ModuleExportStorage.cod)

```cod
export handle type IntrinsicCatalog;
proc "C" IntrinsicCatalog();
export proc "C" catalog_use(
    here work(ref spellings:const SourceBytes in B, ref exports:const ModuleExports in B) -> CompilerStatus,
    handle catalog:IntrinsicCatalog in B
) -> CompilerStatus where {const owner B};
```

The existing launcher supplies one initially empty, fixed-size bits record under its own live owner. It suffices for one rejection. Whole-file recovery requires every recovered diagnostic to reach the normal caller. Keep the primary report available and deliver the ordered sequence using caller-owned storage or synchronous delivery. Repeatedly overwriting the primary record loses earlier diagnostics. Take offsets from scratch-backed nodes while those nodes are live. Resolve the half-open source span and any available related location through the live revision’s line index. Write the existing stage, diagnostic code and available numeric positions into the record. A failure before a revision is available has no source position. In particular, the OS error of a failed open remains available through the ordinary typed acquisition path.

The launcher can read and format retained records after the compiler returns and the source loan closes. Each report must still identify the affected source revision or file when formatting occurs. A sink handle can name the caller’s record, or a checked writable view can supply its storage directly. The write only stores bits. The launcher needs neither source bytes nor scratch references to format them. The booter retains its ordinary compilation status and exception handling. The names and record layout are private to the first launcher.

### Acceptance

- Compare both generators' contracts for the same declarations and target. Check generated constructor and destructor adaptation, both borrowed handle words and synchronous calls in both directions with live lexical access.
- Build and run the first booter through the generated boundary. Use the indexed source and working region to compile [the deferred-release workload](../../workloads/level-1/deferred-release.cod). Verify LLVM output, run it and observe deferred release before the caller handles the failure. Resolve available diagnostic positions before releasing the revision. Check the launcher’s report after release.
- Check wrong-owner and escaped borrows, writable access to readonly source bytes, out-of-bounds or invalid views, incompatible record layout and nested handle fields in by-value records. Check that a constructor which creates a disposable child associates it with its owner before exposing the loan. Reject construction under the wrong CType or an expired owner. Forward two views of one session through a helper and a here body and inspect both C words. Check that a join across independent session owners rejects and that nested launcher invocations use their own loans.
- Compare catalog rows and spellings for both compiler modes, including an exported symbol and a checked exception. Verify a rejection with a known source span, a diagnostic with an available related position, and a source-open failure without a position. Reuse the launcher's result storage for a success and check that no stale diagnostic is reported.
- Exercise successful acquisition and failure after a partial source, scratch or LLVM acquisition. Observe each acquired resource released once in dependency order before the caller’s typed catch runs. Check the declared library exception and its preserved error field, onward propagation, and rejection of an unhandled checked call. On success, observe one final destruction. Check an escaping callback failure separately from normal feedback, including `255u8`.

## Select APIs by application demand

Add bindings as the compiler needs them for context, module, type, value and block construction, verification, selected optimization and native output. Tokenization and parsing are independent of LLVM. Keep compiler algorithms and regional semantic data in CoD. [H-352](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/CHANGELOG.md#h-352) reserves third-party intrinsic extension for a separate SPI plan.

## Ordinary defer and output initialization

[D-22](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/ConstructionAndAcquisition.md#init-destinations-and-declared-place-aliasing) governs provider operations that initialize a caller place. Plain `init n:T in O` and `init ref n:T in O` retain ordinary selected-target reference semantics and initialization responsibility. Explicit `init ref var` or `init ptr var` supplies caller-slot declared place aliasing and `init val var` supplies a caller bits place. A provider must preserve the caller's actual storage and checked path to normal completion. Writes that already occurred remain observable on failure.

[D-17](https://github.com/complyue/cod-project/blob/5989eb8864ab6f2341bbdd2f76903ae8298856ad/design/ExceptionControl.md#deferred-work-and-explicit-scopes) governs auxiliary deferred work. `defer call(...)` prepares the selected callable and arguments at registration and invokes only the final call at scope exit. A deferred block executes its contents during cleanup. This applies to ordinary provider calls reached by these forms. The owned handle's scoped destructor supplies that resource's ownership cleanup.
