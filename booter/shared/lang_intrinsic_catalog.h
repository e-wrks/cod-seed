/*===--- lang_intrinsic_catalog.h - Built-in public selections ------------*/
#ifndef COD_LANG_INTRINSIC_CATALOG_H
#define COD_LANG_INTRINSIC_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#define COD_LANG_EXCEPTION_MODULE "std:exceptions"
#define COD_LANG_ERROR_ROOT_ID 11
#define COD_LANG_EXCEPTION_REGION_DEFAULT (100 * 1024 * 1024)
#define COD_LANG_IO_MODULE "std:io"
#define COD_LANG_PRINT_NAME "print"
#define COD_LANG_TEXT_STORAGE_MODULE "std:text-storage"
#define COD_LANG_COMPILER_WORKSPACE_MODULE "std:compiler-workspace"
#define COD_LANG_WORKSPACE_LIMIT_NAME "workspace_limit"
#define COD_LANG_OS_STORAGE_MODULE "std:os-storage"
#define COD_LANG_RAISE_LOOKUP_IO_NAME "raise_lookup_io"
#define COD_LANG_RAISE_LOOKUP_OOM_NAME "raise_lookup_oom"
#define COD_LANG_TEXT_INTRINSICS(ENTRY) \
  ENTRY(builder_storage, Utf8BuilderStorage, BUILDER_STORAGE, 11) \
  ENTRY(builder_append, append_utf8, BUILDER_APPEND, 12) \
  ENTRY(lexical_result, result_in_scope, LEXICAL_RESULT, 14) \
  ENTRY(text_size, utf8_size, TEXT_SIZE, 15) \
  ENTRY(text_byte, utf8_byte, TEXT_BYTE, 16) \
  ENTRY(text_slice, utf8_slice, TEXT_SLICE, 17) \
  ENTRY(display_operands, prepare_display_operands, DISPLAY_OPERANDS, 18) \
  ENTRY(builder_append_utf8_span, try_append_utf8_span, BUILDER_APPEND_UTF8_SPAN, 22) \
  ENTRY(text_rune, utf8_rune_at, TEXT_RUNE, 23) \
  ENTRY(text_rune_width, utf8_width_at, TEXT_RUNE_WIDTH, 24) \
  ENTRY(decode_utf8_span, try_decode_utf8, DECODE_UTF8_SPAN, 25) \
  ENTRY(rune_precedes, rune_precedes, RUNE_PRECEDES, 26)

/* Keep runtime categories and their public type facts in one definition. */
#define COD_LANG_INTRINSIC_EXCEPTIONS(ENTRY) \
  ENTRY(system, Exception, 0, 0) \
  ENTRY(out_of_memory, OutOfMemoryError, 1, 0) \
  ENTRY(region_capacity_exceeded, RegionCapacityExceededError, 2, 0) \
  ENTRY(invalid_capacity, InvalidCapacityError, 3, 0) \
  ENTRY(null_pointer, NullPointerException, 4, 1) \
  ENTRY(missing_return, MissingReturnError, 5, 0) \
  ENTRY(unsound_runtime_typing, UnsoundRuntimeTypingError, 6, 0) \
  ENTRY(statically_unknown_type, StaticallyUnknownTypeException, 7, 1) \
  ENTRY(index_out_of_bounds, IndexOutOfBoundsError, 8, 0) \
  ENTRY(unexpected_case, UnexpectedCaseError, 9, 0) \
  ENTRY(type_assertion_failed, TypeAssertionFailedError, 10, 0) \
  ENTRY(error_root, Error, COD_LANG_ERROR_ROOT_ID, 0) \
  ENTRY(unhandled_defer, UnhandledDeferError, 12, 0) \
  ENTRY(assertion_failed, AssertionFailedError, 13, 0) \
  ENTRY(rethrown_exception, RethrownException, 14, 1) \
  ENTRY(rethrown_error, RethrownError, 15, 0) \
  ENTRY(inexact, InexactError, 16, 0) \
  ENTRY(io_exception, IOException, 17, 1) \
  ENTRY(disk_space_exhausted, DiskSpaceExhaustedError, 18, 0) \
  ENTRY(backing_io, BackingIOError, 19, 0) \
  ENTRY(invalid_slice_step, InvalidSliceStepError, 20, 0)

/* An identity is read with its kind. These records describe publications
   during checking, independently of a compiler's runtime symbol table. */
enum cod_lang_export_kind {
  COD_LANG_EXCEPTION_TYPE_EXPORT = 1,
  COD_LANG_SYMBOL_EXPORT = 2,
  COD_LANG_WORKSPACE_LIMIT_EXPORT = 19,
  COD_LANG_RAISE_LOOKUP_IO_EXPORT = 20,
  COD_LANG_RAISE_LOOKUP_OOM_EXPORT = 21,
  COD_LANG_FIRST_SOURCE_EXPORT_KIND = 128,
#define COD_LANG_TEXT_EXPORT_KIND(key, spelling, kind, id) COD_LANG_ ## kind ## _EXPORT = id,
  COD_LANG_TEXT_INTRINSICS(COD_LANG_TEXT_EXPORT_KIND)
#undef COD_LANG_TEXT_EXPORT_KIND
};

#ifdef __cplusplus
#define COD_LANG_ASSERT_CATALOG_KIND static_assert
#else
#define COD_LANG_ASSERT_CATALOG_KIND _Static_assert
#endif
#define COD_LANG_CHECK_CATALOG_KIND(id) \
  COD_LANG_ASSERT_CATALOG_KIND((id) > 0 && (id) < COD_LANG_FIRST_SOURCE_EXPORT_KIND, "catalog export kind must be between 1 and 127");
COD_LANG_CHECK_CATALOG_KIND(COD_LANG_EXCEPTION_TYPE_EXPORT)
COD_LANG_CHECK_CATALOG_KIND(COD_LANG_SYMBOL_EXPORT)
COD_LANG_CHECK_CATALOG_KIND(COD_LANG_WORKSPACE_LIMIT_EXPORT)
COD_LANG_CHECK_CATALOG_KIND(COD_LANG_RAISE_LOOKUP_IO_EXPORT)
COD_LANG_CHECK_CATALOG_KIND(COD_LANG_RAISE_LOOKUP_OOM_EXPORT)
#define COD_LANG_CHECK_TEXT_KIND(key, spelling, kind, id) COD_LANG_CHECK_CATALOG_KIND(id)
COD_LANG_TEXT_INTRINSICS(COD_LANG_CHECK_TEXT_KIND)
#undef COD_LANG_CHECK_TEXT_KIND
#undef COD_LANG_CHECK_CATALOG_KIND
#undef COD_LANG_ASSERT_CATALOG_KIND

enum cod_lang_intrinsic_symbol {
  COD_LANG_PRINT_SYMBOL = 0
};

typedef struct cod_lang_intrinsic_export {
  uint64_t module_first, module_past;
  uint64_t name_first, name_past;
  uint64_t identity;
  uint8_t kind, checked;
  uint64_t publishing_module, origin_module, owner_module, owner_identity;
  uint8_t shape;
} cod_lang_intrinsic_export;

/* Byte spans keep the immutable descriptor table free of process pointers.
   Each span excludes the C string terminator. */
typedef struct cod_lang_intrinsic_spellings {
  char exceptions[sizeof(COD_LANG_EXCEPTION_MODULE)];
  char io[sizeof(COD_LANG_IO_MODULE)];
  char print[sizeof(COD_LANG_PRINT_NAME)];
  char text_storage[sizeof(COD_LANG_TEXT_STORAGE_MODULE)];
  char compiler_workspace[sizeof(COD_LANG_COMPILER_WORKSPACE_MODULE)];
  char workspace_limit[sizeof(COD_LANG_WORKSPACE_LIMIT_NAME)];
  char os_storage[sizeof(COD_LANG_OS_STORAGE_MODULE)];
  char raise_lookup_io[sizeof(COD_LANG_RAISE_LOOKUP_IO_NAME)];
  char raise_lookup_oom[sizeof(COD_LANG_RAISE_LOOKUP_OOM_NAME)];
#define COD_LANG_TEXT_FIELD(key, spelling, kind, id) char key[sizeof(#spelling)];
  COD_LANG_TEXT_INTRINSICS(COD_LANG_TEXT_FIELD)
#undef COD_LANG_TEXT_FIELD
#define COD_LANG_SPELLING_FIELD(key, spelling, id, checked) char key[sizeof(#spelling)];
  COD_LANG_INTRINSIC_EXCEPTIONS(COD_LANG_SPELLING_FIELD)
#undef COD_LANG_SPELLING_FIELD
} cod_lang_intrinsic_spellings;

static const cod_lang_intrinsic_spellings cod_lang_intrinsic_names = {
    COD_LANG_EXCEPTION_MODULE, COD_LANG_IO_MODULE, COD_LANG_PRINT_NAME,
    COD_LANG_TEXT_STORAGE_MODULE,
    COD_LANG_COMPILER_WORKSPACE_MODULE, COD_LANG_WORKSPACE_LIMIT_NAME,
    COD_LANG_OS_STORAGE_MODULE, COD_LANG_RAISE_LOOKUP_IO_NAME, COD_LANG_RAISE_LOOKUP_OOM_NAME,
#define COD_LANG_TEXT_VALUE(key, spelling, kind, id) #spelling,
    COD_LANG_TEXT_INTRINSICS(COD_LANG_TEXT_VALUE)
#undef COD_LANG_TEXT_VALUE
#define COD_LANG_SPELLING_VALUE(key, spelling, id, checked) #spelling,
    COD_LANG_INTRINSIC_EXCEPTIONS(COD_LANG_SPELLING_VALUE)
#undef COD_LANG_SPELLING_VALUE
};

#define COD_LANG_SPELLING_SPAN(field, spelling) \
  offsetof(cod_lang_intrinsic_spellings, field), \
  offsetof(cod_lang_intrinsic_spellings, field) + sizeof(spelling) - 1

static const cod_lang_intrinsic_export cod_lang_intrinsic_exports[] = {
#define COD_LANG_EXCEPTION_EXPORT(key, spelling, id, checked) \
  {COD_LANG_SPELLING_SPAN(exceptions, COD_LANG_EXCEPTION_MODULE), COD_LANG_SPELLING_SPAN(key, #spelling), \
      id, COD_LANG_EXCEPTION_TYPE_EXPORT, checked, 0, 0, 0, 0, 0},
    COD_LANG_INTRINSIC_EXCEPTIONS(COD_LANG_EXCEPTION_EXPORT)
#undef COD_LANG_EXCEPTION_EXPORT
    {COD_LANG_SPELLING_SPAN(io, COD_LANG_IO_MODULE), COD_LANG_SPELLING_SPAN(print, COD_LANG_PRINT_NAME),
        COD_LANG_PRINT_SYMBOL, COD_LANG_SYMBOL_EXPORT, 0, 0, 0, 0, 0, 0},
    {COD_LANG_SPELLING_SPAN(compiler_workspace, COD_LANG_COMPILER_WORKSPACE_MODULE),
        COD_LANG_SPELLING_SPAN(workspace_limit, COD_LANG_WORKSPACE_LIMIT_NAME),
        0, COD_LANG_WORKSPACE_LIMIT_EXPORT, 0, 0, 0, 0, 0, 0},
    {COD_LANG_SPELLING_SPAN(os_storage, COD_LANG_OS_STORAGE_MODULE),
        COD_LANG_SPELLING_SPAN(raise_lookup_io, COD_LANG_RAISE_LOOKUP_IO_NAME),
        0, COD_LANG_RAISE_LOOKUP_IO_EXPORT, 0, 0, 0, 0, 0, 0},
    {COD_LANG_SPELLING_SPAN(os_storage, COD_LANG_OS_STORAGE_MODULE),
        COD_LANG_SPELLING_SPAN(raise_lookup_oom, COD_LANG_RAISE_LOOKUP_OOM_NAME),
        0, COD_LANG_RAISE_LOOKUP_OOM_EXPORT, 0, 0, 0, 0, 0, 0},
#define COD_LANG_TEXT_EXPORT(key, spelling, kind, id) \
    {COD_LANG_SPELLING_SPAN(text_storage, COD_LANG_TEXT_STORAGE_MODULE), COD_LANG_SPELLING_SPAN(key, #spelling), \
        0, COD_LANG_ ## kind ## _EXPORT, 0, 0, 0, 0, 0, 0},
    COD_LANG_TEXT_INTRINSICS(COD_LANG_TEXT_EXPORT)
#undef COD_LANG_TEXT_EXPORT
};

#undef COD_LANG_SPELLING_SPAN
#endif
