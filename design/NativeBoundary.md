# Native providers and resource ownership

In [the lexical callback](../workloads/level-2/native-lexical-word-roundtrip.cod),
a C provider receives a loan of two UInt64 words. The callback allocates
8,192 bytes in the same lexical owner. The words must still read
4294967313 and 4294967327. A stale pointer or a narrowed word loses that
result. The [native observer](../workloads/level-2/native-lexical-word-roundtrip-observer.c)
can distinguish movement from an allocation that happened to fit.

[CoD v0.7.1 borrowed locations](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/NativeInterop.md#borrowed-locations) ·
[Scalar results](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/NativeInterop.md#declarations-and-scalar-results) ·
[Native handles](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/NativeInterop.md#native-handles) ·
[Manual placement](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/NativeInterop.md#manual-placement-in-the-c-heap)

## What the generated interface must preserve

Generate the interface from selected declarations, retaining the CoD
callable kind, permissions, result and departures. Keep checking and
library policy in CoD. Use native operations for the required OS, raw
backing and external library primitives. Maintain common C implementations
in [one source tree](../booter/shared/) for both stages.

* Pass an independent scalar by value. For admitted recursively bits-only
  `data "C"` values use the target ABI. For a location carry its actual
  lender, type, access, layout, extent and duration. A present empty range
  is distinct from absence. Check range arithmetic, alignment and extent
  before deriving a view.
* For backed storage keep the [owner, offset and layout](OwnerRelativeReferences.md#layout-belongs-to-the-selected-target)
  even at an immediate C leaf. Resolve again after a callback that can move
  the backing. Keep the original selection through rebinding. A static
  location remains readonly. A native address under `handle` or `crt`
  stays tied to its lender or allocation. A loan of an interior location
  grants no whole-allocation release permission.
* Check transport status before examining an ordinary result. Publish no
  temporary on failure. A successful Boolean needs the complete byte 0
  or 1. Reject 2 through 255 at the boundary before conversion to a bit.
  All patterns of a UInt8 or UInt64 result are valid, including zero.

## When C needs a string value

The [object writer](../booter/docs/LLVMInterop.md#first-declaration-profile) receives an output
filename as bounded UTF-8. Evaluate the [`:CString` assertion](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/libraries/String.md#immutable-text)
once during argument preparation. An embedded zero is valid in `String`.
Reject a known failure statically. Otherwise a failed check raises
`TypeAssertionFailedError` before provider entry. In
[CStringCheck](../workloads/level-2/bin-keys/CStringCheck.cod),
`"A\u{0}1"` reaches the handler and `"A界1"` supplies five bytes.

The [adapter](https://github.com/e-wrks/cod-lang/blob/v0.7.1/design/Utf8Strings.md#borrowing-text-for-a-c-call)
supplies stable bytes with a trailing zero outside that length. If a
callback can move the source, an independent terminated copy can serve
the immutable text for the whole call. Release any temporary even if
preparing a later argument fails. A copy of a mutable array would miss
the callback's writes to the selected target.

## Who owns disposal

A successful owning acquisition creates one cleanup obligation. A borrowed
handle keeps the particular parent witness without inheriting disposal.
Two sessions of the same type are not interchangeable. Keep a borrowed
parent live until the dependent owning child finishes disposal. The
provider must undo partial acquisition on failure.

A scoped effect can install the owning handle and lend the active
selection. Restore its predecessor through [cleanup](Cleanup.md). Keep
a native disposal hook entirely in native code, including callbacks from
libraries it closes. Register CoD work needing the resource separately so
it runs while the resource remains live.

## Tracing the generated provider

The [provider guide](../booter/docs/LLVMInterop.md#generated-c-providers-for-the-first-booter)
owns the detailed interface and stage limitations. Follow the actual
consumer when selecting evidence.

| Caller | Evidence to preserve |
| --- | --- |
| [Catalog and saved row](../booter/docs/LLVMInterop.md#typed-c-views-and-independent-values) | Decode each stored field with its actual width. A saved image remains readonly through projection. |
| [Nested callbacks](../booter/docs/LLVMInterop.md#regional-loans-across-callbacks) | Each suspended frame resolves the original selection again. A valid read in the innermost frame cannot establish correct resumption of the outer two. |
| [Source revision](../booter/docs/LLVMInterop.md#native-c-as-a-virtual-owner) | The bytes and line rows share one actual revision. Check each range against its own declared extent. |
| [Dependent handle](../booter/docs/LLVMInterop.md#dependent-owning-handle-construction) | Retain the actual parent until disposal of the child. Preserve the current installation through [handle effects](../booter/docs/LLVMInterop.md#owning-native-handle-effects). |
| [Native enum](../booter/docs/CompilerPipeline.md#enum-assertions-in-source-and-object-commands) | Use the declared backing and case membership at both boundaries. A sparse domain can have a hole below its largest code. Check an input before entering the body and a returned code after successful transport. |

The [driver status](../booter/cod/CompilerStatus.cod) is a practical
example. The earlier eight codes included 0 for success, 1 for rejection
and 7 for source-open failure. This declaration also has
`DiagnosticsIncomplete` at 8. Generate the admitted domain from the
declaration. An old round trip of codes 0 through 7 cannot establish the
current set. Keep CLI observations separate from stub-only outcomes.

Use an exact-width C type of matching signedness and emit a scoped
constant for each published name. Reject a missing exact mapping.
Aliases can denote the same value. Check sparse domains by membership
before entering CoD or publishing normal feedback. An unknown code takes
the `COD_NATIVE_BOUNDARY_ERROR` path. Check completion before touching
normal result storage. A protected callback departure or acquisition
failure may leave that storage uninitialized. The same byte can be valid
on an ordinary `u8` interface.

## Implementation and limits

Follow [seed providers](../seed/lang_c_provider.hh), booter
[native declarations](../booter/cod/semantics/NativeDeclarations.cod) and
[provider generation](../booter/cod/providers/). The
[LLVM session](../booter/docs/LLVMInterop.md#llvm-session-ownership)
illustrates one owning resource with typed views. Compare
[Boolean results](../booter/docs/LLVMInterop.md#ordinary-native-boolean-results),
[regional callbacks](../workloads/level-2/native-region-roundtrip.cod) and
[readonly saved rows](../workloads/level-2/native-saved-catalog-rows.cod).
Use the generated pair for the selected package and build. Cross-release
provider compatibility and production swarm-qualified resources need their
own evidence.
