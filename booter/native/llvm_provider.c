#include "cod_providers.h"
#include "path_owner.h"

#include "cod_sha256.h"
#include "compile_diagnostic.h"
#include "lang_llvm_commands_c.h"
#include "lang_llvm_object_c.h"

#include <llvm-c/BitWriter.h>

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(UINTPTR_MAX <= UINT64_MAX, "LLVM handles require a pointer that fits in a handle word");
_Static_assert(sizeof(cod_native_llvm_construct_row1) == sizeof(cod_llvm_command), "unexpected command width");
_Static_assert(sizeof(cod_native_llvm_construct_units_row1) == sizeof(cod_llvm_command), "unexpected command width");
#define COMMAND_OFFSET(field) \
  _Static_assert(offsetof(cod_native_llvm_construct_row1, field) == offsetof(cod_llvm_command, field), \
                 "unexpected command field position"); \
  _Static_assert(offsetof(cod_native_llvm_construct_units_row1, field) == offsetof(cod_llvm_command, field), \
                 "unexpected command field position")
COMMAND_OFFSET(opcode);
COMMAND_OFFSET(a);
COMMAND_OFFSET(b);
COMMAND_OFFSET(c);
COMMAND_OFFSET(d);
#undef COMMAND_OFFSET

_Static_assert(sizeof(float) == sizeof(uint32_t) && FLT_RADIX == 2 && FLT_MANT_DIG == 24, "expected binary32");
_Static_assert(sizeof(double) == sizeof(uint64_t) && DBL_MANT_DIG == 53, "expected binary64");

static uint64_t binary32_word(float value) {
  uint32_t bits;
  memcpy(&bits, &value, sizeof(bits));
  return bits;
}

static uint64_t binary64_word(double value) {
  uint64_t bits;
  memcpy(&bits, &value, sizeof(bits));
  return bits;
}

cod_native_status cod_native_llvm_sha256_impl(cod_native_llvm_sha256_view0 source, uint64_t used,
    cod_native_llvm_sha256_view2 digest, COD_BOOL *result) {
  const uint8_t *bytes = cod_native_llvm_sha256_view0_data(source);
  uint8_t *out = cod_native_llvm_sha256_view2_data(digest);
  *result = bytes && used <= source.count && used <= SIZE_MAX && out && digest.count == 32;
  if (*result) cod_sha256(bytes, (size_t)used, out);
  return COD_NATIVE_OK;
}

cod_native_status cod_native_llvm_decimal_bits_impl(cod_native_llvm_decimal_bits_view0 source,
    uint64_t first, uint64_t past, uint8_t width, uint64_t *result) {
  *result = UINT64_MAX;
  const uint8_t *bytes = cod_native_llvm_decimal_bits_view0_data(source);
  if (!bytes || first >= past || past > source.count || past > SIZE_MAX || past - first > UINT_MAX ||
      (width != 32 && width != 64)) return COD_NATIVE_OK;

  /* The CoD lexer has accepted the signed decimal spelling in this span. */
  LLVMContextRef context = LLVMContextCreate();
  LLVMTypeRef type = width == 32 ? LLVMFloatTypeInContext(context) : LLVMDoubleTypeInContext(context);
  LLVMValueRef literal = LLVMConstRealOfStringAndSize(type, (const char *)bytes + first, (unsigned)(past - first));
  LLVMBool loses_info;
  const double value = LLVMConstRealGetDouble(literal, &loses_info);
  if (!loses_info && isfinite(value)) {
    *result = width == 32 ? binary32_word((float)value) : binary64_word(value);
  }
  LLVMContextDispose(context);
  return COD_NATIVE_OK;
}

cod_native_status cod_native_llvm_exact_integer_float_impl(uint64_t magnitude, uint8_t negative, uint8_t width,
    uint64_t *result) {
  if (width == 32) {
    const float value = (float)magnitude;
    *result = binary32_word(negative ? -value : value);
  } else {
    const double value = (double)magnitude;
    *result = binary64_word(negative ? -value : value);
  }
  return COD_NATIVE_OK;
}

cod_native_status cod_native_llvm_widen_binary32_impl(uint32_t bits, uint64_t *result) {
  float value;
  memcpy(&value, &bits, sizeof(value));
  *result = binary64_word((double)value);
  return COD_NATIVE_OK;
}

cod_native_status cod_native_lexical_span_host_impl(uint8_t *result) {
#if defined(__linux__)
  *result = 1;
#else
  *result = 0;
#endif
  return COD_NATIVE_OK;
}

cod_native_status cod_native_LLVMSession_construct_impl(uint64_t *resource, cod_native_LLVMSession_failure *failure) {
  cod_llvm_session *session = calloc(1, sizeof(*session));
  if (!session || !cod_llvm_session_open(session, "cod-booter")) {
    free(session);
    failure->status = llvm_construction_failed;
    return COD_NATIVE_FAILURE;
  }
  *resource = (uint64_t)(uintptr_t)session;
  return COD_NATIVE_OK;
}

void cod_native_LLVMSession_destroy_impl(uint64_t resource) {
  cod_llvm_session *session = (cod_llvm_session *)(uintptr_t)resource;
  cod_llvm_session_release(session);
  free(session);
}

static cod_llvm_session *llvm_session(cod_native_LLVMSession_borrow handle) {
  return handle.payload == handle.owner ? (cod_llvm_session *)(uintptr_t)handle.payload : NULL;
}

cod_native_status cod_native_llvm_construct_impl(cod_native_LLVMSession_borrow resource,
                                                cod_native_llvm_construct_view1 commands,
                                                cod_native_llvm_construct_view2 source,
                                                uint64_t used, uint64_t functions, uint64_t labels,
                                                uint64_t slots, uint8_t *status) {
  cod_llvm_session *session = llvm_session(resource);
  if (!session) return COD_NATIVE_BOUNDARY_ERROR;
  if (used > commands.count || (uint64_t)(size_t)used != used || (uint64_t)(size_t)functions != functions ||
      (uint64_t)(size_t)labels != labels || (uint64_t)(size_t)slots != slots ||
      (uint64_t)(size_t)source.count != source.count) {
    *status = llvm_invalid_command_range;
    return COD_NATIVE_OK;
  }
  const cod_llvm_command_unit unit = {
    .records = cod_native_llvm_construct_view1_data(commands), .count = (size_t)used,
    .labels = (size_t)labels, .slots = (size_t)slots,
    .source = cod_native_llvm_construct_view2_data(source), .source_size = (size_t)source.count
  };
  *status = cod_llvm_construct_units(session, &unit, 1, (size_t)functions) ? llvm_ok : llvm_construction_failed;
  return COD_NATIVE_OK;
}

static bool llvm_prefix(uint64_t used, uint64_t capacity, size_t width, const void *base) {
  return used <= capacity && used <= (uint64_t)PTRDIFF_MAX / width && (!used || base);
}

static bool llvm_range(uint64_t first, uint64_t past, uint64_t used) {
  return first <= past && past <= used;
}

cod_native_status cod_native_llvm_construct_units_impl(cod_native_LLVMSession_borrow resource,
    cod_native_llvm_construct_units_view1 commands, cod_native_llvm_construct_units_view2 units,
    cod_native_llvm_construct_units_view3 literals, cod_native_llvm_construct_units_view4 spellings,
    cod_native_llvm_construct_units_view5 names, uint64_t command_count, uint64_t unit_count,
    uint64_t literal_count, uint64_t spelling_size, uint64_t name_size, uint64_t functions, uint8_t *status) {
  cod_llvm_session *session = llvm_session(resource);
  if (!session) return COD_NATIVE_BOUNDARY_ERROR;
  const cod_native_llvm_construct_units_row1 *command_rows = cod_native_llvm_construct_units_view1_data(commands);
  const cod_native_llvm_construct_units_row2 *unit_rows = cod_native_llvm_construct_units_view2_data(units);
  const cod_native_llvm_construct_units_row3 *literal_rows = cod_native_llvm_construct_units_view3_data(literals);
  const uint8_t *spelling_bytes = cod_native_llvm_construct_units_view4_data(spellings);
  const uint8_t *name_bytes = cod_native_llvm_construct_units_view5_data(names);
  *status = llvm_invalid_command_range;
  if (!unit_count || !functions || functions != (size_t)functions ||
      !llvm_prefix(command_count, commands.count, sizeof(*command_rows), command_rows) ||
      !llvm_prefix(unit_count, units.count, sizeof(*unit_rows), unit_rows) ||
      !llvm_prefix(literal_count, literals.count, sizeof(*literal_rows), literal_rows) ||
      !llvm_prefix(spelling_size, spellings.count, 1, spelling_bytes) ||
      !llvm_prefix(name_size, names.count, 1, name_bytes) ||
      unit_count > PTRDIFF_MAX / sizeof(cod_llvm_command_unit) ||
      literal_count > PTRDIFF_MAX / sizeof(cod_llvm_literal_spelling))
    return COD_NATIVE_OK;

  cod_llvm_command_unit *native_units = calloc((size_t)unit_count, sizeof(*native_units));
  cod_llvm_literal_spelling *native_literals = NULL;
  if (!native_units) {
    *status = llvm_construction_failed;
    return COD_NATIVE_OK;
  }
  if (literal_count) {
    native_literals = malloc((size_t)literal_count * sizeof(*native_literals));
    if (!native_literals) {
      *status = llvm_construction_failed;
      goto done;
    }
  }
  for (size_t i = 0; i < (size_t)literal_count; ++i) {
    const cod_native_llvm_construct_units_row3 *range = &literal_rows[i];
    if (!llvm_range(range->first, range->past, spelling_size) || range->past == range->first) goto done;
    native_literals[i] = (cod_llvm_literal_spelling){
      .bytes = spelling_bytes + (size_t)range->first, .size = (size_t)(range->past - range->first)
    };
  }
  for (size_t i = 0; i < (size_t)unit_count; ++i) {
    const cod_native_llvm_construct_units_row2 *row = &unit_rows[i];
    if (!llvm_range(row->command_first, row->command_past, command_count) ||
        row->command_first == row->command_past ||
        !llvm_range(row->literal_first, row->literal_past, literal_count) ||
        row->name_first >= row->name_past || row->name_past >= name_size ||
        row->source_size != (size_t)row->source_size ||
        row->labels != (size_t)row->labels || row->slots != (size_t)row->slots)
      goto done;
    const uint8_t *spelling = name_bytes + (size_t)row->name_first;
    const size_t length = (size_t)(row->name_past - row->name_first);
    if (spelling[length] || memchr(spelling, 0, length)) goto done;
    const size_t unit_literals = (size_t)(row->literal_past - row->literal_first);
    native_units[i] = (cod_llvm_command_unit){
      .records = command_rows + (size_t)row->command_first,
      .count = (size_t)(row->command_past - row->command_first),
      .labels = (size_t)row->labels, .slots = (size_t)row->slots,
      .source_size = (size_t)row->source_size, .source_name = (const char *)spelling,
      .literals = unit_literals ? native_literals + (size_t)row->literal_first : NULL,
      .literal_count = unit_literals
    };
  }
  *status = cod_llvm_construct_units(session, native_units, (size_t)unit_count, (size_t)functions)
      ? llvm_ok : llvm_construction_failed;
done:
  free(native_literals);
  free(native_units);
  return COD_NATIVE_OK;
}

cod_native_status cod_native_llvm_verify_impl(cod_native_LLVMSession_borrow resource, uint8_t *status) {
  const cod_llvm_session *session = llvm_session(resource);
  if (!session) return COD_NATIVE_BOUNDARY_ERROR;
  /* Verify the target layout that will be serialized in both IR formats. */
  *status = llvm_emission_failed;
  if (!cod_llvm_configure_object_target(session->module)) return COD_NATIVE_OK;
  char *message = NULL;
  *status = LLVMVerifyModule(session->module, LLVMReturnStatusAction, &message) ? llvm_verification_failed : llvm_ok;
  if (message) LLVMDisposeMessage(message);
  return COD_NATIVE_OK;
}

cod_native_status cod_native_llvm_emit_bitcode_impl(cod_native_LLVMSession_borrow resource,
                                                   cod_native_Path_borrow output, uint8_t *status) {
  cod_llvm_session *session = llvm_session(resource);
  const cod_booter_path_owner *path = cod_booter_path_selected(output);
  if (!session || !path) return COD_NATIVE_BOUNDARY_ERROR;
  *status = llvm_emission_failed;
  LLVMMemoryBufferRef buffer = LLVMWriteBitcodeToMemoryBuffer(session->module);
  if (buffer) {
    *status = cod_llvm_publish_bytes(LLVMGetBufferStart(buffer), LLVMGetBufferSize(buffer),
                                     path->bytes) ? llvm_ok : llvm_bitcode_publication_failed;
    LLVMDisposeMemoryBuffer(buffer);
  }
  return COD_NATIVE_OK;
}

cod_native_status cod_native_llvm_emit_ir_impl(cod_native_LLVMSession_borrow resource,
                                              cod_native_Path_borrow output, uint8_t *status) {
  cod_llvm_session *session = llvm_session(resource);
  const cod_booter_path_owner *path = cod_booter_path_selected(output);
  if (!session || !path) return COD_NATIVE_BOUNDARY_ERROR;
  *status = llvm_emission_failed;
  char *text = LLVMPrintModuleToString(session->module);
  if (text) {
    *status = cod_llvm_publish_bytes(text, strlen(text), path->bytes) ? llvm_ok : llvm_ir_publication_failed;
    LLVMDisposeMessage(text);
  }
  return COD_NATIVE_OK;
}

cod_native_status cod_native_llvm_emit_object_impl(cod_native_LLVMSession_borrow resource,
                                                  cod_native_Path_borrow output, uint8_t *status) {
  cod_llvm_session *session = llvm_session(resource);
  const cod_booter_path_owner *path = cod_booter_path_selected(output);
  if (!session || !path) return COD_NATIVE_BOUNDARY_ERROR;
  cod_llvm_object_result result = cod_llvm_emit_object(session->module);
  *status = llvm_emission_failed;
  if (result.status == COD_LLVM_OBJECT_OK)
    *status = cod_llvm_publish_bytes(LLVMGetBufferStart(result.object), LLVMGetBufferSize(result.object),
                                     path->bytes) ? llvm_ok : llvm_publication_failed;
  cod_llvm_object_release(&result);
  return COD_NATIVE_OK;
}
