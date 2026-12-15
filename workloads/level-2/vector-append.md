# Appending a sheet or a visit

[The client](vector-append.cod) appends A and F to a vector of sheet
references. A failed attempt to append B leaves both sheets in order.
After a retry and a second F, changing the original F to 41 makes the
two occurrences sum to 82.

The byte vector starts full. It appends its own first element, 19.
The old loan still works after growth fails. After a successful retry
the client changes the first byte to 31 and reads the second byte
through the new storage. Both that byte and the saved value must be 19.

Use the default compiler width. The observer varies the owner width. Emit
its C provider and object or bitcode with the same compiler. Link them
with [the observer](vector-append-observer.c), libcod-runtime.a and
`-Wl,--wrap=cod_lang_region_reserve`. Include the provider directory,
`booter/shared`, `booter/shared/include` and `booter/shared/runtime`.
The observer requires one refused reservation and one successful
replacement of that size for each case and owner width.

The [catalog prefix](catalog-vector-prefix.cod) separately checks
reservation and explicit publication. ModuleIndex must finish the
association before it publishes the new length.
[Collections, collection operations](https://github.com/e-wrks/cod-lang/blob/618ca6d22e9882f3108886ec8a249d868da716ee/spec/libraries/Collections.md#collection-operations)
