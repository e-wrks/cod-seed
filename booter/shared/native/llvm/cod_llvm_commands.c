#include "../../lang_llvm_commands_c.h"
#include "../../lang_dbmr_llvm_c.h"
#include "../../lang_llvm_object_c.h"
#include "../../lang_llvm_host_entry_c.h"
#include "../../lang_text_literal.h"
#include "../../lang_intrinsic_catalog.h"
#include "../../runtime/cod_lang_runtime.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint64_t cod_llvm_stable_action_bit = UINT64_C(1) << 63;

static inline uint64_t cod_llvm_fatal_category(cod_llvm_fatal_reason fault) {
  return UINT64_MAX - (uint64_t)fault;
}

typedef struct cod_llvm_function {
  LLVMValueRef value;
  size_t unit;
  uint64_t action_tag;
  uint32_t action_ordinal;
  bool begun;
  bool here_entry;
} cod_llvm_function;

typedef struct cod_llvm_action_selection {
  uint64_t tag;
  size_t entry;
  cod_llvm_literal_spelling meaning;
} cod_llvm_action_selection;

typedef struct cod_llvm_exception_name {
  uint64_t category, site, offset;
  const char *source;
  cod_llvm_literal_spelling spelling;
} cod_llvm_exception_name;

typedef struct cod_llvm_dbmr_descriptors {
  LLVMValueRef narrow, wide;
} cod_llvm_dbmr_descriptors;

typedef struct cod_llvm_construction {
  cod_llvm_session *session;
  LLVMTypeRef word, result, pointer;
  /* In a graph with explicit transfers the first internal argument is
     the surviving caller's outcome address. Ordinary calls in this
     activation share a separate temporary after copying each result. */
  bool transfers;
  LLVMValueRef call_outcome;
  LLVMTypeRef *word_parameters, *native_parameters;
  cod_llvm_function *functions;
  LLVMValueRef *slots, *arguments;
  LLVMBasicBlockRef *blocks;
  LLVMValueRef current, print, format, program, entry_active, entry_failure;
  LLVMValueRef host_arguments, actor_pending, actor_called;
  LLVMValueRef action_table, action_lookup;
  LLVMTypeRef action_table_type;
  LLVMBasicBlockRef entry;
  const cod_llvm_command_unit *units;
  cod_llvm_exception_name *exception_names;
  cod_llvm_action_selection *action_selections;
  cod_llvm_dbmr_descriptors *dbmr_schemas;
  size_t exception_name_count, exception_name_capacity;
  size_t action_selection_count, action_selection_capacity;
  size_t dbmr_schema_count, dbmr_schema_capacity;
  size_t unit_count, unit_index, function_count, functions_to_begin;
  uint64_t site_base, site_limit;
  unsigned argument_count, argument_capacity;
  bool owned_outcomes;
  bool native_arguments;
  bool host_argv, actor_outcomes;
  unsigned bounds_words;
} cod_llvm_construction;

static inline cod_llvm_command cod_llvm_word_record(const void *records, size_t index) {
  cod_llvm_command command;
  memcpy(&command, (const unsigned char *)records + index * sizeof(command), sizeof(command));
  return command;
}

static inline LLVMValueRef cod_llvm_word(cod_llvm_construction *state, uint64_t number) {
  return LLVMConstInt(state->word, number, 0);
}

static inline LLVMValueRef cod_llvm_allocate_words(cod_llvm_construction *state, uint64_t count) {
  LLVMBuilderRef builder = state->session->builder;
  LLVMBasicBlockRef current = LLVMGetInsertBlock(builder);
  LLVMValueRef first = LLVMGetFirstInstruction(state->entry);
  if (first) LLVMPositionBuilderBefore(builder, first);
  else LLVMPositionBuilderAtEnd(builder, state->entry);
  LLVMValueRef address = LLVMBuildArrayAlloca(builder, state->word, cod_llvm_word(state, count), "");
  LLVMPositionBuilderAtEnd(builder, current);
  return address;
}

static inline LLVMValueRef cod_llvm_slot(cod_llvm_construction *state, uint64_t index) {
  if (!state->slots[index]) state->slots[index] = cod_llvm_allocate_words(state, 1);
  return state->slots[index];
}

static inline LLVMValueRef cod_llvm_read_word(cod_llvm_construction *state, uint64_t index) {
  return LLVMBuildLoad2(state->session->builder, state->word, cod_llvm_slot(state, index), "");
}

static inline void cod_llvm_write_word(cod_llvm_construction *state, uint64_t index, LLVMValueRef value) {
  LLVMBuildStore(state->session->builder, value, cod_llvm_slot(state, index));
}

static inline LLVMValueRef cod_llvm_read_address(cod_llvm_construction *state, uint64_t index) {
  return LLVMBuildIntToPtr(state->session->builder, cod_llvm_read_word(state, index), state->pointer, "");
}

static LLVMValueRef cod_llvm_array_data(cod_llvm_construction *state, LLVMValueRef header) {
  LLVMBuilderRef builder = state->session->builder;
  LLVMContextRef context = state->session->context;
  LLVMValueRef one = cod_llvm_word(state, 1);
  LLVMValueRef offset_word = LLVMBuildGEP2(builder, state->word, header, &one, 1, "");
  LLVMValueRef offset = LLVMBuildLoad2(builder, state->word, offset_word, "array.inline_offset");
  LLVMBasicBlockRef managed = LLVMAppendBasicBlockInContext(context, state->current, "array.inline");
  LLVMBasicBlockRef foreign = LLVMAppendBasicBlockInContext(context, state->current, "array.foreign");
  LLVMBasicBlockRef joined = LLVMAppendBasicBlockInContext(context, state->current, "array.data");
  LLVMBuildCondBr(builder, LLVMBuildIsNull(builder, offset, ""), foreign, managed);

  LLVMPositionBuilderAtEnd(builder, managed);
  LLVMValueRef inline_data = LLVMBuildGEP2(builder, LLVMInt8TypeInContext(context), header, &offset, 1, "");
  LLVMBuildBr(builder, joined);

  LLVMPositionBuilderAtEnd(builder, foreign);
  LLVMValueRef two = cod_llvm_word(state, 2);
  LLVMValueRef data_word = LLVMBuildGEP2(builder, state->word, header, &two, 1, "");
  LLVMValueRef foreign_data = LLVMBuildLoad2(builder, state->pointer, data_word, "");
  LLVMBuildBr(builder, joined);

  LLVMPositionBuilderAtEnd(builder, joined);
  LLVMValueRef data = LLVMBuildPhi(builder, state->pointer, "");
  LLVMValueRef addresses[] = {inline_data, foreign_data};
  LLVMBasicBlockRef origins[] = {managed, foreign};
  LLVMAddIncoming(data, addresses, origins, 2);
  return data;
}

static LLVMValueRef cod_llvm_text_size(cod_llvm_construction *state, LLVMValueRef text) {
  return LLVMBuildLoad2(state->session->builder, state->word, text, "");
}

static LLVMValueRef cod_llvm_text_bytes(cod_llvm_construction *state, LLVMValueRef text) {
  LLVMValueRef header = cod_llvm_word(state, 1);
  return LLVMBuildGEP2(state->session->builder, state->word, text, &header, 1, "");
}

static char *cod_llvm_literal_name(const cod_llvm_command_unit *unit, const char *prefix, uint64_t first, uint64_t past) {
  if (first >= past || past > unit->source_size) return NULL;
  // The canonical source and span identify the site across command units.
  char suffix[2 * 20 + sizeof("..")];
  const int suffix_length = snprintf(suffix, sizeof(suffix), ".%" PRIu64 ".%" PRIu64, first, past);
  if (suffix_length < 0 || (size_t)suffix_length >= sizeof(suffix)) return NULL;
  const char *source_name = unit->source_name ? unit->source_name : "";
  const size_t prefix_length = strlen(prefix);
  const size_t source_length = strlen(source_name);
  if (source_length > SIZE_MAX - prefix_length - (size_t)suffix_length - 1) return NULL;
  char *name = malloc(prefix_length + source_length + (size_t)suffix_length + 1);
  if (!name) return NULL;
  memcpy(name, prefix, prefix_length);
  memcpy(name + prefix_length, source_name, source_length);
  memcpy(name + prefix_length + source_length, suffix, (size_t)suffix_length + 1);
  return name;
}

static LLVMValueRef cod_llvm_text_literal(cod_llvm_construction *state, uint64_t first, uint64_t past, uint64_t id) {
  const cod_llvm_command_unit *unit = &state->units[state->unit_index];
  if (past > unit->source_size || first > past || past - first < 2) return NULL;
  const size_t extent = (size_t)(past - first);
  const uint8_t *spelling;
  if (id) {
    if (id > unit->literal_count || unit->literals[id - 1].size != extent) return NULL;
    spelling = unit->literals[id - 1].bytes;
  } else {
    if (!unit->source) return NULL;
    spelling = unit->source + first;
  }
  if (!spelling) return NULL;
  const size_t delimiter = cod_text_literal_delimiter(spelling, extent);
  if (!delimiter || extent < 2 * delimiter || memcmp(spelling, spelling + extent - delimiter, delimiter)) return NULL;
  char *name = cod_llvm_literal_name(unit, "cod.text.", first, past);
  if (!name) return NULL;
  LLVMValueRef global = LLVMGetNamedGlobal(state->session->module, name);
  if (global) {
    free(name);
    return global;
  }
  const size_t width = extent - 2 * delimiter;
  uint8_t *bytes = malloc(width ? width : 1);
  if (!bytes) {
    free(name);
    return NULL;
  }
  size_t length;
  if (cod_decode_text_literal(spelling + delimiter, width, delimiter == 3, bytes, &length)) {
    free(bytes);
    free(name);
    return NULL;
  }
  LLVMValueRef contents = LLVMConstStringInContext2(state->session->context, (const char *)bytes, length, false);
  free(bytes);
  LLVMValueRef fields[] = {cod_llvm_word(state, length), contents};
  LLVMValueRef value = LLVMConstStructInContext(state->session->context, fields, 2, false);
  global = LLVMAddGlobal(state->session->module, LLVMTypeOf(value), name);
  free(name);
  LLVMSetInitializer(global, value);
  LLVMSetGlobalConstant(global, true);
  LLVMSetLinkage(global, LLVMPrivateLinkage);
  return global;
}

static bool cod_llvm_array_literal(cod_llvm_construction *state, const cod_llvm_command_unit *unit,
    size_t first_element, cod_llvm_command literal) {
  const uint64_t count = literal.d / 4;
  const unsigned layout = (unsigned)(literal.d % 4);
  if (layout == 3) return false;
  LLVMBasicBlockRef block = LLVMGetInsertBlock(state->session->builder);
  if (!block || LLVMGetBasicBlockTerminator(block) || literal.a >= unit->slots ||
      count > unit->count - first_element || count > SIZE_MAX / sizeof(LLVMValueRef)) return false;
  LLVMValueRef *elements = count ? malloc((size_t)count * sizeof(*elements)) : NULL;
  if (count && !elements) return false;
  LLVMTypeRef element = layout == 1 ? LLVMInt8TypeInContext(state->session->context) :
                        layout == 2 ? LLVMInt32TypeInContext(state->session->context) : state->word;
  const uint64_t maximum = layout == 1 ? UINT8_MAX : layout == 2 ? UINT32_MAX : UINT64_MAX;
  for (size_t i = 0; i < count; ++i) {
    const cod_llvm_command item = cod_llvm_word_record(unit->records, first_element + i);
    if (item.opcode == COD_LLVM_ARRAY_LITERAL_ELEMENT && !item.b && !item.c && !item.d &&
        item.a <= maximum) {
      elements[i] = LLVMConstInt(element, item.a, false);
      continue;
    }
    if (item.opcode == COD_LLVM_ARRAY_LITERAL_TEXT && layout == 0 && !item.a) {
      LLVMValueRef text = cod_llvm_text_literal(state, item.b, item.c, item.d);
      if (text) {
        elements[i] = LLVMConstPtrToInt(text, state->word);
        continue;
      }
    }
    free(elements);
    return false;
  }
  LLVMValueRef fields[] = {cod_llvm_word(state, count), cod_llvm_word(state, 16),
    LLVMConstArray2(element, elements, count)};
  free(elements);
  LLVMValueRef value = LLVMConstStructInContext(state->session->context, fields, 3, false);
  LLVMValueRef global = LLVMAddGlobal(state->session->module, LLVMTypeOf(value), "cod.array");
  LLVMSetInitializer(global, value);
  LLVMSetGlobalConstant(global, true);
  LLVMSetLinkage(global, LLVMPrivateLinkage);
  cod_llvm_write_word(state, literal.a, LLVMConstPtrToInt(global, state->word));
  return true;
}

static LLVMValueRef cod_llvm_runtime_call(cod_llvm_construction *state, const char *name, LLVMTypeRef result,
                                         LLVMTypeRef *parameters, LLVMValueRef *arguments, unsigned count) {
  LLVMModuleRef module = state->session->module;
  LLVMTypeRef type = LLVMFunctionType(result, parameters, count, false);
  LLVMValueRef function = LLVMGetNamedFunction(module, name);
  if (!function) function = LLVMAddFunction(module, name, type);
  return LLVMBuildCall2(state->session->builder, type, function, arguments, count, "");
}

static void cod_llvm_dispose_exception(cod_llvm_construction *state, LLVMValueRef owner) {
  if (!owner) return;
  LLVMBuilderRef builder = state->session->builder;
  LLVMContextRef context = state->session->context;
  LLVMBasicBlockRef dispose = LLVMAppendBasicBlockInContext(context, state->current, "exception.dispose");
  LLVMBasicBlockRef done = LLVMAppendBasicBlockInContext(context, state->current, "exception.disposed");
  LLVMBuildCondBr(builder, LLVMBuildIsNotNull(builder, owner, ""), dispose, done);
  LLVMPositionBuilderAtEnd(builder, dispose);
  LLVMTypeRef types[] = {state->pointer};
  LLVMValueRef args[] = {owner};
  cod_llvm_runtime_call(state, "cod_lang_release_exception_region", LLVMVoidTypeInContext(context),
                        types, args, 1);
  LLVMBuildBr(builder, done);
  LLVMPositionBuilderAtEnd(builder, done);
}

static void cod_llvm_release_exception(cod_llvm_construction *state, uint64_t slot) {
  LLVMValueRef owner = cod_llvm_read_address(state, slot);
  cod_llvm_write_word(state, slot, cod_llvm_word(state, 0));
  cod_llvm_dispose_exception(state, owner);
}

static void cod_llvm_supply_exception_site(cod_llvm_construction *state);

static LLVMValueRef cod_llvm_bounds_word(cod_llvm_construction *state, uint64_t base, unsigned field) {
  return field < state->bounds_words ? cod_llvm_read_word(state, base + field) : cod_llvm_word(state, 0);
}

typedef struct cod_llvm_bounds {
  LLVMValueRef words[COD_LLVM_MAX_BOUNDS_WORDS];
} cod_llvm_bounds;

static cod_llvm_bounds cod_llvm_bounds_at(cod_llvm_construction *state, uint64_t base) {
  cod_llvm_bounds bounds;
  for (unsigned word = 0; word < COD_LLVM_MAX_BOUNDS_WORDS; ++word)
    bounds.words[word] = cod_llvm_bounds_word(state, base, word);
  return bounds;
}

enum {
#define COD_LLVM_CATEGORY(key, spelling, id, checked) COD_LLVM_EXCEPTION_##key = id,
  COD_LANG_INTRINSIC_EXCEPTIONS(COD_LLVM_CATEGORY)
#undef COD_LLVM_CATEGORY
};

static LLVMValueRef cod_llvm_is_bounds(cod_llvm_construction *state, LLVMValueRef category) {
  return LLVMBuildICmp(state->session->builder, LLVMIntEQ, category,
      cod_llvm_word(state, COD_LLVM_EXCEPTION_index_out_of_bounds), "");
}

static bool cod_llvm_bounds_command(cod_llvm_construction *state, cod_llvm_command command) {
  const size_t slots = state->units[state->unit_index].slots;
  const uint64_t a = command.a, b = command.b, c = command.c;
  if (command.d) return false;
  if (command.opcode == COD_LLVM_BOUNDS_RANGE) {
    if (a >= slots || (b != 0 && b != COD_LANG_BOUNDS_SIGNED_INDEX) || c ||
        state->bounds_words != COD_LLVM_MAX_BOUNDS_WORDS ||
        slots - a < state->bounds_words || slots < COD_LLVM_PENDING_BOUNDS + state->bounds_words) return false;
    cod_llvm_bounds bounds = cod_llvm_bounds_at(state, a);
    if (b)
      bounds.words[4] = LLVMBuildOr(state->session->builder, bounds.words[4], cod_llvm_word(state, b), "");
    for (unsigned word = 0; word < state->bounds_words; ++word)
      cod_llvm_write_word(state, COD_LLVM_PENDING_BOUNDS + word, bounds.words[word]);
    return true;
  }
  if (b >= slots) return false;
  if (command.opcode == COD_LLVM_BOUNDS_COMPACT) {
    if (a >= slots || c || slots < COD_LLVM_PENDING_BOUNDS + state->bounds_words) return false;
    cod_llvm_write_word(state, COD_LLVM_PENDING_BOUNDS, cod_llvm_read_word(state, a));
    cod_llvm_write_word(state, COD_LLVM_PENDING_BOUNDS + 1, cod_llvm_read_word(state, b));
    for (unsigned word = COD_LLVM_COMPACT_BOUNDS_WORDS; word < state->bounds_words; ++word)
      cod_llvm_write_word(state, COD_LLVM_PENDING_BOUNDS + word, cod_llvm_word(state, 0));
    return true;
  }
  if (a >= slots || state->bounds_words > slots - a) return false;
  if (command.opcode == COD_LLVM_BOUNDS_COPY) {
    if (c || state->bounds_words > slots - b) return false;
    for (unsigned word = 0; word < state->bounds_words; ++word)
      cod_llvm_write_word(state, a + word, cod_llvm_read_word(state, b + word));
    return true;
  }
  if (c > PTRDIFF_MAX / sizeof(uint64_t) - state->bounds_words) return false;
  if (!state->bounds_words) return true;
  LLVMBuilderRef builder = state->session->builder;
  LLVMValueRef record = cod_llvm_read_address(state, b);
  for (unsigned word = 0; word < state->bounds_words; ++word) {
    LLVMValueRef offset = cod_llvm_word(state, c + word);
    LLVMValueRef place = LLVMBuildGEP2(builder, state->word, record, &offset, 1, "");
    if (command.opcode == COD_LLVM_BOUNDS_STORE)
      LLVMBuildStore(builder, cod_llvm_read_word(state, a + word), place);
    else
      cod_llvm_write_word(state, a + word, LLVMBuildLoad2(builder, state->word, place, ""));
  }
  return true;
}

static bool cod_llvm_host_path_selector(uint64_t path) {
  return path == COD_HOST_EXECUTABLE || path == COD_HOST_LAUNCH_DIR ||
      path == COD_HOST_ENTRY_MODULE_PATH || path == COD_HOST_LAUNCHER_EXECUTABLE ||
      path == COD_HOST_ENTRY_MODULE_DIR || path == COD_HOST_PROJECT_ROOT;
}

static bool cod_llvm_construct_exception(cod_llvm_construction *state, cod_llvm_command command) {
  LLVMBuilderRef builder = state->session->builder;
  LLVMContextRef context = state->session->context;
  const uint64_t a = command.a, b = command.b, c = command.c, d = command.d;
  const size_t slots = state->units[state->unit_index].slots;
  if (a >= slots) return false;
  switch (command.opcode) {
    case COD_LLVM_EXCEPTION_ACQUIRE: {
      if (!b || b > COD_LANG_EXCEPTION_REGION_DEFAULT || !c || c > _Alignof(max_align_t) || (c & (c - 1)) || d)
        return false;
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef types[] = {state->word, state->word, state->word};
      LLVMValueRef args[] = {
        cod_llvm_word(state, COD_LANG_EXCEPTION_REGION_DEFAULT), cod_llvm_word(state, b), cod_llvm_word(state, c)
      };
      LLVMValueRef owner = cod_llvm_runtime_call(state, "cod_lang_acquire_exception_region",
          state->pointer, types, args, 3);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, owner, state->word, ""));
      return true;
    }
    case COD_LLVM_EXCEPTION_STORAGE:
    case COD_LLVM_EXCEPTION_ROOT: {
      if (!state->owned_outcomes || b >= slots || d) return false;
      const bool root_requested = command.opcode == COD_LLVM_EXCEPTION_ROOT;
      if (root_requested ? (!c || c > COD_LANG_EXCEPTION_REGION_DEFAULT) : c != 0) return false;
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef owner_types[] = {state->pointer};
      LLVMValueRef owner_args[] = {cod_llvm_read_address(state, b)};
      LLVMValueRef storage = cod_llvm_runtime_call(state, "cod_lang_exception_storage",
          state->pointer, owner_types, owner_args, 1);
      LLVMValueRef address = storage;
      if (root_requested) {
        LLVMTypeRef address_types[] = {state->pointer, state->word, state->word};
        LLVMValueRef address_args[] = {storage, cod_llvm_word(state, 0), cod_llvm_word(state, c)};
        address = cod_llvm_runtime_call(state, "cod_lang_region_address",
            state->pointer, address_types, address_args, 3);
      }
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, address, state->word, ""));
      return true;
    }
    case COD_LLVM_EXCEPTION_STORE:
    case COD_LLVM_EXCEPTION_LOAD: {
      if (!state->owned_outcomes || b >= slots ||
          (d != 1 && d != 4 && d != 8) || c > COD_LANG_EXCEPTION_REGION_DEFAULT - d)
        return false;
      LLVMValueRef offset = cod_llvm_word(state, c);
      LLVMTypeRef byte = LLVMInt8TypeInContext(context);
      LLVMTypeRef type = LLVMIntTypeInContext(context, (unsigned)d * CHAR_BIT);
      LLVMValueRef address = LLVMBuildGEP2(builder, byte, cod_llvm_read_address(state, b), &offset, 1, "");
      if (command.opcode == COD_LLVM_EXCEPTION_STORE) {
        LLVMValueRef word = cod_llvm_read_word(state, a);
        LLVMValueRef value = d == 8 ? word : LLVMBuildTrunc(builder, word, type, "");
        LLVMSetAlignment(LLVMBuildStore(builder, value, address), 1);
      } else {
        LLVMValueRef value = LLVMBuildLoad2(builder, type, address, "");
        LLVMSetAlignment(value, 1);
        cod_llvm_write_word(state, a, d == 8 ? value : LLVMBuildZExt(builder, value, state->word, ""));
      }
      return true;
    }
    case COD_LLVM_EXCEPTION_MOVE:
      if (b >= slots || a == b || c || d) return false;
      if (state->owned_outcomes) {
        cod_llvm_write_word(state, a, cod_llvm_read_word(state, b));
        cod_llvm_write_word(state, b, cod_llvm_word(state, 0));
      }
      return true;
    case COD_LLVM_EXCEPTION_RELEASE:
      if (b || c || d) return false;
      if (state->owned_outcomes) cod_llvm_release_exception(state, a);
      return true;
    case COD_LLVM_DEFER_AGGREGATE: {
      if (!state->owned_outcomes || b >= slots || c >= slots || a == c || d) return false;
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef types[] = {state->word, state->pointer};
      LLVMValueRef args[] = {cod_llvm_read_word(state, b), cod_llvm_slot(state, c)};
      LLVMValueRef owner = cod_llvm_runtime_call(state, "cod_lang_acquire_deferred_aggregate",
          state->pointer, types, args, 2);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, owner, state->word, ""));
      return true;
    }
    case COD_LLVM_DEFER_RETAIN: {
      if (!state->owned_outcomes || b > 1 || c >= slots || slots - c < 2 + state->bounds_words ||
          d >= slots || a == d) return false;
      LLVMTypeRef word = state->word, pointer = state->pointer;
      LLVMValueRef zero = cod_llvm_word(state, 0);
      LLVMValueRef category = cod_llvm_read_word(state, c);
      LLVMValueRef has_bounds = cod_llvm_is_bounds(state, category);
      cod_llvm_bounds bounds = cod_llvm_bounds_at(state, c + 2);
      for (unsigned i = 0; i < COD_LLVM_MAX_BOUNDS_WORDS; ++i)
        bounds.words[i] = LLVMBuildSelect(builder, has_bounds, bounds.words[i], zero, "");
      LLVMTypeRef types[] = {pointer, word, word, word, word, word, word, pointer, word, word, word, word};
      LLVMValueRef args[] = {
        cod_llvm_read_address(state, a), cod_llvm_word(state, b),
        category, cod_llvm_read_word(state, c + 1), bounds.words[0], bounds.words[1], zero,
        cod_llvm_read_address(state, d), zero, bounds.words[2], bounds.words[3], bounds.words[4]
      };
      const bool range = state->bounds_words == COD_LLVM_MAX_BOUNDS_WORDS;
      cod_llvm_runtime_call(state, range ? "cod_lang_retain_deferred_failure_range" : "cod_lang_retain_deferred_failure",
          LLVMVoidTypeInContext(context), types, args, range ? sizeof(args) / sizeof(*args) : 9);
      cod_llvm_write_word(state, d, zero);
      return true;
    }
    default:
      return false;
  }
}

/* This object reports byte positions directly in its own entry function.
   The shared runtime's optional source-context hook has no prefix here. */
static void cod_llvm_supply_exception_site(cod_llvm_construction *state) {
  LLVMModuleRef module = state->session->module;
  if (LLVMGetNamedFunction(module, "cod_lang_exception_site")) return;
  LLVMTypeRef type = LLVMFunctionType(state->pointer, &state->word, 1, false);
  LLVMValueRef function = LLVMAddFunction(module, "cod_lang_exception_site", type);
  LLVMBuilderRef builder = state->session->builder;
  LLVMBasicBlockRef current = LLVMGetInsertBlock(builder);
  LLVMPositionBuilderAtEnd(builder, LLVMAppendBasicBlockInContext(state->session->context, function, ""));
  LLVMBuildRet(builder, LLVMConstNull(state->pointer));
  if (current) LLVMPositionBuilderAtEnd(builder, current);
  else LLVMClearInsertionPosition(builder);
}

static inline bool cod_llvm_local_block(cod_llvm_construction *state, uint64_t index) {
  return index < state->units[state->unit_index].labels && state->blocks[index] &&
      LLVMGetBasicBlockParent(state->blocks[index]) == state->current;
}

static inline void cod_llvm_print_word(cod_llvm_construction *state, uint64_t index) {
  cod_llvm_session *session = state->session;
  if (!state->print) {
    LLVMTypeRef pointer = LLVMPointerTypeInContext(session->context, 0);
    LLVMTypeRef type = LLVMFunctionType(LLVMInt32TypeInContext(session->context), &pointer, 1, 1);
    state->print = LLVMAddFunction(session->module, "printf", type);
    state->format = LLVMBuildGlobalStringPtr(session->builder, "%" PRIu64 "\n", "format.word");
  }
  LLVMValueRef args[] = {state->format, cod_llvm_read_word(state, index)};
  LLVMBuildCall2(session->builder, LLVMGlobalGetValueType(state->print), state->print, args, 2, "");
}

static void cod_llvm_finish_exception_history(cod_llvm_construction *state) {
  cod_llvm_runtime_call(state, "cod_lang_exception_finish",
      LLVMVoidTypeInContext(state->session->context), NULL, NULL, 0);
}

static void cod_llvm_emit_process_exit(cod_llvm_construction *state, LLVMValueRef status) {
  LLVMTypeRef status_type = LLVMTypeOf(status);
  LLVMTypeRef result_type = LLVMVoidTypeInContext(state->session->context);
  cod_llvm_runtime_call(state, "exit", result_type, &status_type, &status, 1);
  LLVMBuildUnreachable(state->session->builder);
}

static void cod_llvm_finish_failure(cod_llvm_construction *state, LLVMValueRef owner, bool terminal,
    LLVMBasicBlockRef next) {
  LLVMContextRef context = state->session->context;
  LLVMBuilderRef builder = state->session->builder;
  LLVMTypeRef status_type = LLVMInt32TypeInContext(context);
  LLVMValueRef status = LLVMConstInt(status_type, 70, false);
  cod_llvm_dispose_exception(state, owner);
  if (next) {
    LLVMBuildBr(builder, next);
  } else if (terminal) {
    cod_llvm_finish_exception_history(state);
    cod_llvm_emit_process_exit(state, status);
  } else {
    LLVMBuildRet(builder, status);
  }
}

static void cod_llvm_report_bounds_details(cod_llvm_construction *state, LLVMValueRef category,
    cod_llvm_bounds bounds) {
  if (!state->bounds_words) return;
  cod_llvm_supply_exception_site(state);
  LLVMContextRef context = state->session->context;
  LLVMBuilderRef builder = state->session->builder;
  LLVMBasicBlockRef report = LLVMAppendBasicBlockInContext(context, state->current, "failure.bounds");
  LLVMBasicBlockRef done = LLVMAppendBasicBlockInContext(context, state->current, "failure.reported");
  LLVMBuildCondBr(builder, cod_llvm_is_bounds(state, category), report, done);
  LLVMPositionBuilderAtEnd(builder, report);
  LLVMTypeRef types[] = {state->word, state->word, state->word, state->word, state->word};
  cod_llvm_runtime_call(state, "cod_lang_report_index_bounds", LLVMVoidTypeInContext(context),
                        types, bounds.words, COD_LLVM_MAX_BOUNDS_WORDS);
  LLVMBuildBr(builder, done);
  LLVMPositionBuilderAtEnd(builder, done);
}

static void cod_llvm_report_failure(cod_llvm_construction *state, LLVMValueRef printer,
    LLVMValueRef category, LLVMValueRef offset, LLVMValueRef owner, cod_llvm_bounds bounds,
    bool terminal, LLVMBasicBlockRef next) {
  LLVMBuilderRef builder = state->session->builder;
  LLVMTypeRef i32 = LLVMInt32TypeInContext(state->session->context);
  const char *const fault_formats[COD_LLVM_FAULT_COUNT][2] = {
    [COD_LLVM_FAULT_ADD] = {"u64 addition overflow\n", "byte %" PRIu64 ": u64 addition overflow\n"},
    [COD_LLVM_FAULT_MULTIPLY] = {"u64 multiplication overflow\n", "byte %" PRIu64 ": u64 multiplication overflow\n"},
    [COD_LLVM_FAULT_SUBTRACT] = {"u64 subtraction overflow\n", "byte %" PRIu64 ": u64 subtraction overflow\n"},
    [COD_LLVM_FAULT_I64_SUBTRACT] = {"i64 subtraction overflow\n", "byte %" PRIu64 ": i64 subtraction overflow\n"},
    [COD_LLVM_FAULT_I64_ADD] = {"i64 addition overflow\n", "byte %" PRIu64 ": i64 addition overflow\n"},
    [COD_LLVM_FAULT_I64_MULTIPLY] = {"i64 multiplication overflow\n", "byte %" PRIu64 ": i64 multiplication overflow\n"},
    [COD_LLVM_FAULT_I64_DIVIDE] = {"i64 division overflow\n", "byte %" PRIu64 ": i64 division overflow\n"},
    [COD_LLVM_FAULT_ZERO_DIVISOR] = {"division by zero\n", "byte %" PRIu64 ": division by zero\n"},
    [COD_LLVM_FAULT_INVALID_NATIVE] = {"invalid native provider status\n", "byte %" PRIu64 ": invalid native provider status\n"},
    [COD_LLVM_FAULT_BYTE_ADD] = {"u8 addition overflow\n", "byte %" PRIu64 ": u8 addition overflow\n"},
    [COD_LLVM_FAULT_BYTE_MULTIPLY] = {"u8 multiplication overflow\n", "byte %" PRIu64 ": u8 multiplication overflow\n"},
    [COD_LLVM_FAULT_BYTE_SUBTRACT] = {"u8 subtraction overflow\n", "byte %" PRIu64 ": u8 subtraction overflow\n"},
    [COD_LLVM_FAULT_U32_ADD] = {"u32 addition overflow\n", "byte %" PRIu64 ": u32 addition overflow\n"},
    [COD_LLVM_FAULT_U32_MULTIPLY] = {"u32 multiplication overflow\n", "byte %" PRIu64 ": u32 multiplication overflow\n"},
    [COD_LLVM_FAULT_U32_SUBTRACT] = {"u32 subtraction overflow\n", "byte %" PRIu64 ": u32 subtraction overflow\n"},
  };
  LLVMValueRef format = LLVMBuildGlobalStringPtr(builder, offset
      ? "byte %" PRIu64 ": unhandled CoD exception %" PRIu64 "\n"
      : "unhandled CoD exception %" PRIu64 "\n", "");
  for (int fault = 0; fault < COD_LLVM_FAULT_COUNT; ++fault) {
    LLVMValueRef fault_format = LLVMBuildGlobalStringPtr(builder, fault_formats[fault][offset != NULL], "");
    LLVMValueRef matches = LLVMBuildICmp(builder, LLVMIntEQ, category,
        cod_llvm_word(state, cod_llvm_fatal_category(fault)), "");
    format = LLVMBuildSelect(builder, matches, fault_format, format, "");
  }
  LLVMValueRef slice_step_format = LLVMBuildGlobalStringPtr(builder, offset
      ? "byte %" PRIu64 ": uncaught std:exceptions::InvalidSliceStepError\n"
      : "uncaught std:exceptions::InvalidSliceStepError\n", "");
  LLVMValueRef invalid_slice_step = LLVMBuildICmp(builder, LLVMIntEQ, category,
      cod_llvm_word(state, COD_LLVM_EXCEPTION_invalid_slice_step), "");
  format = LLVMBuildSelect(builder, invalid_slice_step, slice_step_format, format, "");
  if (state->bounds_words) {
    LLVMValueRef headline = LLVMBuildGlobalStringPtr(builder, offset
        ? "byte %" PRIu64 ": uncaught IndexOutOfBoundsError"
        : "uncaught IndexOutOfBoundsError", "");
    format = LLVMBuildSelect(builder, cod_llvm_is_bounds(state, category), headline, format, "");
  }
  LLVMValueRef args[] = {LLVMConstInt(i32, 2, 0), format, offset ? offset : category, category};
  LLVMBuildCall2(builder, LLVMGlobalGetValueType(printer), printer, args, offset ? 4 : 3, "");
  cod_llvm_report_bounds_details(state, category, bounds);
  cod_llvm_finish_failure(state, owner, terminal, next);
}

static void cod_llvm_report_unit_failure(cod_llvm_construction *state, LLVMValueRef printer,
    LLVMValueRef category, LLVMValueRef site, LLVMValueRef owner, cod_llvm_bounds bounds,
    bool terminal, LLVMBasicBlockRef next_block) {
  cod_llvm_session *session = state->session;
  LLVMBuilderRef builder = session->builder;
  LLVMBasicBlockRef located = LLVMAppendBasicBlockInContext(session->context, state->current, "failure.located");
  LLVMBasicBlockRef unlocated = LLVMAppendBasicBlockInContext(session->context, state->current, "failure.unlocated");
  LLVMValueRef present = LLVMBuildICmp(builder, LLVMIntNE, site, cod_llvm_word(state, 0), "");
  LLVMValueRef bounded = LLVMBuildICmp(builder, LLVMIntULT, site, cod_llvm_word(state, state->site_limit), "");
  LLVMBuildCondBr(builder, LLVMBuildAnd(builder, present, bounded, ""), located, unlocated);
  LLVMPositionBuilderAtEnd(builder, unlocated);
  cod_llvm_report_failure(state, printer, category, NULL, owner, bounds, terminal, next_block);

  LLVMPositionBuilderAtEnd(builder, located);
  LLVMValueRef name = LLVMBuildGlobalStringPtr(builder, state->units[0].source_name, "");
  LLVMValueRef base = cod_llvm_word(state, 1);
  uint64_t next = 1;
  for (size_t i = 1; i < state->unit_count; ++i) {
    next += state->units[i - 1].source_size + UINT64_C(1);
    LLVMValueRef candidate_base = cod_llvm_word(state, next);
    LLVMValueRef candidate_name = LLVMBuildGlobalStringPtr(builder, state->units[i].source_name, "");
    LLVMValueRef same_or_later = LLVMBuildICmp(builder, LLVMIntUGE, site, candidate_base, "");
    name = LLVMBuildSelect(builder, same_or_later, candidate_name, name, "");
    base = LLVMBuildSelect(builder, same_or_later, candidate_base, base, "");
  }
  LLVMTypeRef i32 = LLVMInt32TypeInContext(session->context);
  LLVMValueRef prefix = LLVMBuildGlobalStringPtr(builder, "%s: ", "");
  LLVMValueRef args[] = {LLVMConstInt(i32, 2, 0), prefix, name};
  LLVMBuildCall2(builder, LLVMGlobalGetValueType(printer), printer, args, 3, "");
  cod_llvm_report_failure(state, printer, category, LLVMBuildSub(builder, site, base, ""), owner,
      bounds, terminal, next_block);
}

static LLVMValueRef cod_llvm_raw_name(cod_llvm_construction *state, cod_llvm_literal_spelling name) {
  LLVMModuleRef module = state->session->module;
  LLVMValueRef bytes = LLVMConstStringInContext2(state->session->context, (const char *)name.bytes, name.size, false);
  LLVMValueRef address = LLVMAddGlobal(module, LLVMTypeOf(bytes), "exception.name");
  LLVMSetInitializer(address, bytes);
  LLVMSetLinkage(address, LLVMPrivateLinkage);
  LLVMSetGlobalConstant(address, true);
  LLVMSetUnnamedAddress(address, LLVMGlobalUnnamedAddr);
  return address;
}

static void cod_llvm_report_named_failure(cod_llvm_construction *state, LLVMValueRef printer,
    LLVMValueRef category, LLVMValueRef site, LLVMValueRef owner, cod_llvm_bounds bounds,
    bool terminal, LLVMBasicBlockRef next) {
  if (!state->exception_name_count) return;
  cod_llvm_session *session = state->session;
  LLVMBuilderRef builder = session->builder;
  LLVMValueRef name = LLVMConstNull(state->pointer);
  LLVMValueRef qualification = LLVMConstNull(state->pointer);
  LLVMValueRef source = LLVMConstNull(state->pointer);
  LLVMValueRef offset = cod_llvm_word(state, 0);
  for (size_t i = 0; i < state->exception_name_count; ++i) {
    const cod_llvm_exception_name *entry = &state->exception_names[i];
    LLVMValueRef match_category = LLVMBuildICmp(builder, LLVMIntEQ, category, cod_llvm_word(state, entry->category), "");
    LLVMValueRef match_site = LLVMBuildICmp(builder, LLVMIntEQ, site, cod_llvm_word(state, entry->site), "");
    LLVMValueRef match = LLVMBuildAnd(builder, match_category, match_site, "");
    LLVMValueRef display;
    if (entry->category == COD_LLVM_EXCEPTION_index_out_of_bounds) {
      static const char unqualified[] = "IndexOutOfBoundsError";
      const bool alias = entry->spelling.size != sizeof(unqualified) - 1 ||
          memcmp(entry->spelling.bytes, unqualified, sizeof(unqualified) - 1) != 0;
      display = alias ? cod_llvm_raw_name(state, entry->spelling)
          : LLVMBuildGlobalStringPtr(builder, "std:exceptions::IndexOutOfBoundsError", "");
      LLVMValueRef suffix = LLVMBuildGlobalStringPtr(builder,
          alias ? " (std:exceptions::IndexOutOfBoundsError)" : "", "");
      qualification = LLVMBuildSelect(builder, match, suffix, qualification, "");
    } else {
      display = cod_llvm_raw_name(state, entry->spelling);
    }
    name = LLVMBuildSelect(builder, match, display, name, "");
    source = LLVMBuildSelect(builder, match, LLVMBuildGlobalStringPtr(builder, entry->source, ""), source, "");
    offset = LLVMBuildSelect(builder, match, cod_llvm_word(state, entry->offset), offset, "");
  }
  LLVMBasicBlockRef named = LLVMAppendBasicBlockInContext(session->context, state->current, "failure.named");
  LLVMBasicBlockRef unnamed = LLVMAppendBasicBlockInContext(session->context, state->current, "failure.unnamed");
  LLVMBuildCondBr(builder, LLVMBuildIsNotNull(builder, name, ""), named, unnamed);
  LLVMPositionBuilderAtEnd(builder, named);
  LLVMTypeRef i32 = LLVMInt32TypeInContext(session->context);
  LLVMValueRef format = LLVMBuildGlobalStringPtr(builder, "%s: byte %" PRIu64 ": unhandled CoD exception %s\n", "");
  if (state->bounds_words) {
    LLVMValueRef bounds_format = LLVMBuildGlobalStringPtr(builder,
        "%s: byte %" PRIu64 ": uncaught %s%s", "");
    format = LLVMBuildSelect(builder, cod_llvm_is_bounds(state, category), bounds_format, format, "");
  }
  LLVMValueRef args[] = {LLVMConstInt(i32, 2, 0), format, source, offset, name, qualification};
  LLVMBuildCall2(builder, LLVMGlobalGetValueType(printer), printer, args, state->bounds_words ? 6 : 5, "");
  cod_llvm_report_bounds_details(state, category, bounds);
  cod_llvm_finish_failure(state, owner, terminal, next);
  LLVMPositionBuilderAtEnd(builder, unnamed);
}

static void cod_llvm_report_uncaught(cod_llvm_construction *state, LLVMValueRef category,
    LLVMValueRef site, LLVMValueRef owner, cod_llvm_bounds bounds,
    bool terminal, LLVMBasicBlockRef next) {
  LLVMValueRef printer = cod_llvm_stderr_printer(state->session);
  cod_llvm_report_named_failure(state, printer, category, site, owner, bounds, terminal, next);
  if (state->unit_count == 1)
    cod_llvm_report_failure(state, printer, category, site, owner, bounds, terminal, next);
  else cod_llvm_report_unit_failure(state, printer, category, site, owner, bounds, terminal, next);
}

static void cod_llvm_finish_program(cod_llvm_construction *state, uint64_t category_slot, uint64_t site_slot) {
  cod_llvm_session *session = state->session;
  LLVMBuilderRef builder = session->builder;
  LLVMValueRef category = cod_llvm_read_word(state, category_slot);
  LLVMTypeRef i32 = LLVMInt32TypeInContext(session->context);
  LLVMBasicBlockRef success = LLVMAppendBasicBlockInContext(session->context, state->current, "program.success");
  LLVMBasicBlockRef failure = LLVMAppendBasicBlockInContext(session->context, state->current, "program.failure");
  LLVMValueRef normal = LLVMBuildICmp(builder, LLVMIntEQ, category, cod_llvm_word(state, 0), "");
  LLVMBuildCondBr(builder, normal, success, failure);
  LLVMPositionBuilderAtEnd(builder, success);
  if (state->entry_active) {
    LLVMBuildStore(builder, LLVMConstNull(LLVMInt1TypeInContext(session->context)), state->entry_active);
    cod_llvm_finish_exception_history(state);
  }
  LLVMBuildRet(builder, LLVMConstInt(i32, 0, 0));

  LLVMPositionBuilderAtEnd(builder, failure);
  LLVMValueRef site = cod_llvm_read_word(state, site_slot);
  LLVMValueRef owner = state->owned_outcomes
      ? cod_llvm_read_address(state, COD_LLVM_PENDING_EXCEPTION_OWNER) : NULL;
  cod_llvm_report_uncaught(state, category, site, owner,
      cod_llvm_bounds_at(state, COD_LLVM_PENDING_BOUNDS), false, NULL);
}

static void cod_llvm_finish_retained_program(cod_llvm_construction *state, uint64_t fatal_slot,
    uint64_t category_slot, uint64_t site_slot) {
  LLVMContextRef context = state->session->context;
  LLVMBuilderRef builder = state->session->builder;
  LLVMValueRef category = cod_llvm_read_word(state, category_slot);
  LLVMValueRef fatal_site = cod_llvm_read_word(state, fatal_slot);
  LLVMValueRef zero = cod_llvm_word(state, 0);
  LLVMValueRef ordinary_failure = LLVMBuildICmp(builder, LLVMIntNE, category, zero, "");
  LLVMValueRef native_failure = LLVMBuildICmp(builder, LLVMIntNE, fatal_site, zero, "");
  LLVMBasicBlockRef original = LLVMAppendBasicBlockInContext(context, state->current, "shutdown.original");
  LLVMBasicBlockRef check_fatal = LLVMAppendBasicBlockInContext(context, state->current, "shutdown.check.fatal");
  LLVMBasicBlockRef fatal = LLVMAppendBasicBlockInContext(context, state->current, "shutdown.fatal");
  LLVMBasicBlockRef finish = LLVMAppendBasicBlockInContext(context, state->current, "shutdown.finish");
  LLVMBuildCondBr(builder, ordinary_failure, original, check_fatal);
  LLVMPositionBuilderAtEnd(builder, original);
  LLVMValueRef site = cod_llvm_read_word(state, site_slot);
  LLVMValueRef owner = state->owned_outcomes
      ? cod_llvm_read_address(state, COD_LLVM_PENDING_EXCEPTION_OWNER) : NULL;
  cod_llvm_report_uncaught(state, category, site, owner,
      cod_llvm_bounds_at(state, COD_LLVM_PENDING_BOUNDS), false, check_fatal);
  LLVMPositionBuilderAtEnd(builder, check_fatal);
  LLVMBuildCondBr(builder, native_failure, fatal, finish);
  LLVMPositionBuilderAtEnd(builder, fatal);
  cod_llvm_report_uncaught(state, cod_llvm_word(state, cod_llvm_fatal_category(COD_LLVM_FAULT_INVALID_NATIVE)),
      fatal_site, NULL, cod_llvm_bounds_at(state, COD_LLVM_PENDING_BOUNDS), false, finish);
  LLVMPositionBuilderAtEnd(builder, finish);
  if (state->entry_active) {
    LLVMBuildStore(builder, LLVMConstNull(LLVMInt1TypeInContext(context)), state->entry_active);
    cod_llvm_finish_exception_history(state);
  }
  LLVMTypeRef i32 = LLVMInt32TypeInContext(context);
  LLVMValueRef failed = LLVMBuildOr(builder, ordinary_failure, native_failure, "");
  LLVMBuildRet(builder, LLVMBuildSelect(builder, failed, LLVMConstInt(i32, 70, false), LLVMConstInt(i32, 0, false), ""));
}

static inline bool cod_llvm_checked_arithmetic(cod_llvm_construction *state, cod_llvm_command command) {
  const size_t slots = state->units[state->unit_index].slots;
  if (command.a >= slots || command.b >= slots || command.c >= slots || command.d >= slots)
    return false;

  LLVMBuilderRef builder = state->session->builder;
  LLVMValueRef left = cod_llvm_read_word(state, command.b);
  LLVMValueRef right = cod_llvm_read_word(state, command.c);
  static const unsigned word_opcodes[] = {
    COD_LLVM_ADD, COD_LLVM_SUBTRACT, COD_LLVM_MULTIPLY, COD_LLVM_DIVIDE, COD_LLVM_REMAINDER
  };
  const bool byte = command.opcode >= COD_LLVM_BYTE_ADD && command.opcode <= COD_LLVM_BYTE_REMAINDER;
  const bool u32 = command.opcode >= COD_LLVM_U32_ADD && command.opcode <= COD_LLVM_U32_REMAINDER;
  const bool signed_word = command.opcode >= COD_LLVM_I64_ADD && command.opcode <= COD_LLVM_I64_REMAINDER;
  const bool narrow = byte || u32;
  unsigned opcode = command.opcode;
  LLVMTypeRef type = state->word;
  if (signed_word) opcode = word_opcodes[opcode - COD_LLVM_I64_ADD];
  if (narrow) {
    opcode = word_opcodes[opcode - (byte ? COD_LLVM_BYTE_ADD : COD_LLVM_U32_ADD)];
    type = LLVMIntTypeInContext(state->session->context, byte ? 8 : 32);
    left = LLVMBuildTrunc(builder, left, type, "");
    right = LLVMBuildTrunc(builder, right, type, "");
  }
  LLVMValueRef value, failed, category;
  const LLVMValueRef ok = cod_llvm_word(state, 0);
  if (opcode == COD_LLVM_DIVIDE || opcode == COD_LLVM_REMAINDER) {
    failed = LLVMBuildICmp(builder, LLVMIntEQ, right, LLVMConstInt(type, 0, false), "");
    category = LLVMBuildSelect(builder, failed, cod_llvm_word(state, cod_llvm_fatal_category(COD_LLVM_FAULT_ZERO_DIVISOR)),
        ok, "");
    /* A failed operation never delivers the resulting word. Still avoid
       undefined LLVM division and remainder while computing the outcome. */
    LLVMValueRef unavailable = failed;
    if (signed_word) {
      LLVMValueRef minimum = LLVMBuildICmp(builder, LLVMIntEQ, left, LLVMConstInt(type, UINT64_C(1) << 63, false), "");
      LLVMValueRef negative_one = LLVMBuildICmp(builder, LLVMIntEQ, right, LLVMConstInt(type, UINT64_MAX, false), "");
      LLVMValueRef overflow = LLVMBuildAnd(builder, minimum, negative_one, "");
      unavailable = LLVMBuildOr(builder, failed, overflow, "");
      if (opcode == COD_LLVM_DIVIDE)
        category = LLVMBuildSelect(builder, overflow, cod_llvm_word(state, cod_llvm_fatal_category(COD_LLVM_FAULT_I64_DIVIDE)),
            category, "");
    }
    LLVMValueRef divisor = LLVMBuildSelect(builder, unavailable, LLVMConstInt(type, 1, false), right, "");
    if (signed_word)
      value = opcode == COD_LLVM_DIVIDE ? LLVMBuildSDiv(builder, left, divisor, "")
                                        : LLVMBuildSRem(builder, left, divisor, "");
    else
      value = opcode == COD_LLVM_DIVIDE ? LLVMBuildUDiv(builder, left, divisor, "")
                                        : LLVMBuildURem(builder, left, divisor, "");
  } else {
    const char *name;
    cod_llvm_fatal_reason fault;
    switch (opcode) {
      case COD_LLVM_ADD:
        fault = signed_word ? COD_LLVM_FAULT_I64_ADD
                            : byte ? COD_LLVM_FAULT_BYTE_ADD : u32 ? COD_LLVM_FAULT_U32_ADD : COD_LLVM_FAULT_ADD;
        name = signed_word ? "llvm.sadd.with.overflow" : "llvm.uadd.with.overflow";
        break;
      case COD_LLVM_MULTIPLY:
        fault = signed_word ? COD_LLVM_FAULT_I64_MULTIPLY
                            : byte ? COD_LLVM_FAULT_BYTE_MULTIPLY : u32 ? COD_LLVM_FAULT_U32_MULTIPLY : COD_LLVM_FAULT_MULTIPLY;
        name = signed_word ? "llvm.smul.with.overflow" : "llvm.umul.with.overflow";
        break;
      case COD_LLVM_SUBTRACT:
        fault = signed_word ? COD_LLVM_FAULT_I64_SUBTRACT
                            : byte ? COD_LLVM_FAULT_BYTE_SUBTRACT : u32 ? COD_LLVM_FAULT_U32_SUBTRACT : COD_LLVM_FAULT_SUBTRACT;
        name = signed_word ? "llvm.ssub.with.overflow" : "llvm.usub.with.overflow";
        break;
      default: return false;
    }
    unsigned intrinsic = LLVMLookupIntrinsicID(name, strlen(name));
    if (!intrinsic) return false;
    LLVMValueRef outcome = cod_llvm_build_checked_integer(builder, state->session->module, intrinsic, left, right);
    value = LLVMBuildExtractValue(builder, outcome, 0, "");
    failed = LLVMBuildExtractValue(builder, outcome, 1, "");
    category = LLVMBuildSelect(builder, failed, cod_llvm_word(state, cod_llvm_fatal_category(fault)), ok, "");
  }
  if (narrow) value = LLVMBuildZExt(builder, value, state->word, "");
  cod_llvm_write_word(state, command.a, value);
  cod_llvm_write_word(state, command.d, category);
  return true;
}

static LLVMValueRef cod_llvm_float32(cod_llvm_construction *state, LLVMValueRef bits) {
  LLVMContextRef context = state->session->context;
  LLVMBuilderRef builder = state->session->builder;
  return LLVMBuildBitCast(builder, LLVMBuildTrunc(builder, bits, LLVMInt32TypeInContext(context), ""),
      LLVMFloatTypeInContext(context), "");
}

static LLVMValueRef cod_llvm_float_word(cod_llvm_construction *state, LLVMValueRef value, bool binary32) {
  LLVMBuilderRef builder = state->session->builder;
  LLVMTypeRef integer = binary32 ? LLVMInt32TypeInContext(state->session->context) : state->word;
  LLVMValueRef bits = LLVMBuildBitCast(builder, value, integer, "");
  return binary32 ? LLVMBuildZExt(builder, bits, state->word, "") : bits;
}

static bool cod_llvm_float_arithmetic(cod_llvm_construction *state, cod_llvm_command command) {
  const size_t slots = state->units[state->unit_index].slots;
  if (command.a >= slots || command.b >= slots || command.c >= slots) return false;
  LLVMBuilderRef builder = state->session->builder;
  LLVMValueRef left = cod_llvm_read_word(state, command.b), right = cod_llvm_read_word(state, command.c);
  const bool binary32 = command.opcode == COD_LLVM_F32_ARITHMETIC;
  if (binary32) {
    left = cod_llvm_float32(state, left);
    right = cod_llvm_float32(state, right);
  } else {
    LLVMTypeRef type = LLVMDoubleTypeInContext(state->session->context);
    left = LLVMBuildBitCast(builder, left, type, "");
    right = LLVMBuildBitCast(builder, right, type, "");
  }
  LLVMValueRef value;
  switch (command.d) {
    case COD_LLVM_ADD: value = LLVMBuildFAdd(builder, left, right, ""); break;
    case COD_LLVM_SUBTRACT: value = LLVMBuildFSub(builder, left, right, ""); break;
    case COD_LLVM_MULTIPLY: value = LLVMBuildFMul(builder, left, right, ""); break;
    case COD_LLVM_DIVIDE: value = LLVMBuildFDiv(builder, left, right, ""); break;
    default: return false;
  }
  cod_llvm_write_word(state, command.a, cod_llvm_float_word(state, value, binary32));
  return true;
}

static LLVMValueRef cod_llvm_float_input(cod_llvm_construction *state, size_t slot, bool binary32) {
  LLVMValueRef bits = cod_llvm_read_word(state, slot);
  return binary32 ? cod_llvm_float32(state, bits)
                  : LLVMBuildBitCast(state->session->builder, bits, LLVMDoubleTypeInContext(state->session->context), "");
}

static bool cod_llvm_convert_float(cod_llvm_construction *state, cod_llvm_command command) {
  const size_t slots = state->units[state->unit_index].slots;
  if (command.a >= slots || command.b >= slots || (command.d != 32 && command.d != 64)) return false;
  LLVMBuilderRef builder = state->session->builder;
  LLVMContextRef context = state->session->context;
  const bool binary32 = command.d == 32;
  LLVMTypeRef output = binary32 ? LLVMFloatTypeInContext(context) : LLVMDoubleTypeInContext(context);
  LLVMValueRef value;
  switch (command.c) {
    case 0: value = LLVMBuildUIToFP(builder, cod_llvm_read_word(state, command.b), output, ""); break;
    case 1: value = LLVMBuildSIToFP(builder, cod_llvm_read_word(state, command.b), output, ""); break;
    case 32:
      if (binary32) return false;
      value = LLVMBuildFPExt(builder, cod_llvm_float_input(state, command.b, true), output, "");
      break;
    case 64:
      if (!binary32) return false;
      value = LLVMBuildFPTrunc(builder, cod_llvm_float_input(state, command.b, false), output, "");
      break;
    default: return false;
  }
  cod_llvm_write_word(state, command.a, cod_llvm_float_word(state, value, binary32));
  return true;
}

static bool cod_llvm_float_integer(cod_llvm_construction *state, cod_llvm_command command) {
  const size_t slots = state->units[state->unit_index].slots;
  if (command.a >= slots || command.b >= slots || command.c >= slots || command.a == command.c) return false;
  LLVMBuilderRef builder = state->session->builder;
  const bool signed_result = command.d == 63;
  double limit;
  switch (command.d) {
    case 8: limit = 0x1p8; break;
    case 32: limit = 0x1p32; break;
    case 63: limit = 0x1p63; break;
    case 64: limit = 0x1p64; break;
    default: return false;
  }
  LLVMValueRef input = cod_llvm_float_input(state, command.b, command.opcode == COD_LLVM_F32_INTEGER);
  LLVMTypeRef source = LLVMTypeOf(input);
  LLVMValueRef lower = LLVMConstReal(source, signed_result ? -limit : 0);
  LLVMValueRef upper = LLVMConstReal(source, limit);
  LLVMValueRef fits = LLVMBuildAnd(builder, LLVMBuildFCmp(builder, LLVMRealOGE, input, lower, ""),
      LLVMBuildFCmp(builder, LLVMRealOLT, input, upper, ""), "");
  /* Keep out-of-range values and NaNs out of FPToInt. An exact round
     trip alone would accept the rounded upper endpoint of a wide type. */
  LLVMValueRef safe = LLVMBuildSelect(builder, fits, input, LLVMConstNull(source), "");
  LLVMValueRef result = signed_result ? LLVMBuildFPToSI(builder, safe, state->word, "")
                                      : LLVMBuildFPToUI(builder, safe, state->word, "");
  LLVMValueRef back = signed_result ? LLVMBuildSIToFP(builder, result, source, "")
                                    : LLVMBuildUIToFP(builder, result, source, "");
  LLVMValueRef exact = LLVMBuildAnd(builder, fits, LLVMBuildFCmp(builder, LLVMRealOEQ, input, back, ""), "");
  cod_llvm_write_word(state, command.a, result);
  cod_llvm_write_word(state, command.c, LLVMBuildZExt(builder, exact, state->word, ""));
  return true;
}

static bool cod_llvm_float_compare(cod_llvm_construction *state, cod_llvm_command command) {
  const LLVMRealPredicate predicates[] = {
    LLVMRealOEQ, LLVMRealUNE, LLVMRealOLT, LLVMRealOLE, LLVMRealOGT, LLVMRealOGE
  };
  const size_t slots = state->units[state->unit_index].slots;
  if (command.a >= slots || command.b >= slots || command.c >= slots ||
      command.d >= sizeof(predicates) / sizeof(predicates[0])) return false;
  const bool binary32 = command.opcode == COD_LLVM_F32_COMPARE;
  LLVMBuilderRef builder = state->session->builder;
  LLVMValueRef comparison = LLVMBuildFCmp(builder, predicates[command.d],
      cod_llvm_float_input(state, command.b, binary32), cod_llvm_float_input(state, command.c, binary32), "");
  cod_llvm_write_word(state, command.a, LLVMBuildZExt(builder, comparison, state->word, ""));
  return true;
}

static unsigned cod_llvm_actor_field(const cod_llvm_construction *state) {
  return state->owned_outcomes ? 5 : 4;
}

static unsigned cod_llvm_bounds_field(const cod_llvm_construction *state) {
  return cod_llvm_actor_field(state) + state->actor_outcomes;
}

static LLVMValueRef cod_llvm_result_bounds(cod_llvm_construction *state, LLVMValueRef result, unsigned word) {
  return word < state->bounds_words
      ? LLVMBuildExtractValue(state->session->builder, result, cod_llvm_bounds_field(state) + word, "")
      : cod_llvm_word(state, 0);
}

static void cod_llvm_write_call_result(cod_llvm_construction *state, LLVMValueRef result,
    uint64_t value_slot, uint64_t category_slot) {
  LLVMBuilderRef builder = state->session->builder;
  cod_llvm_write_word(state, value_slot, LLVMBuildExtractValue(builder, result, 0, ""));
  for (unsigned field = 0; field < 3; ++field)
    cod_llvm_write_word(state, category_slot + field, LLVMBuildExtractValue(builder, result, field + 1, ""));
  for (unsigned word = 0; word < state->bounds_words; ++word)
    cod_llvm_write_word(state, COD_LLVM_CALL_BOUNDS + word, cod_llvm_result_bounds(state, result, word));
  if (state->owned_outcomes) {
    LLVMValueRef owner = LLVMBuildExtractValue(builder, result, 4, "");
    cod_llvm_write_word(state, COD_LLVM_CALL_EXCEPTION_OWNER,
        LLVMBuildPtrToInt(builder, owner, state->word, ""));
  }
  if (state->actor_outcomes) {
    LLVMValueRef called = LLVMBuildExtractValue(builder, result, cod_llvm_actor_field(state), "");
    LLVMValueRef pending = LLVMBuildLoad2(builder, state->word, state->actor_pending, "");
    LLVMBuildStore(builder, called, state->actor_called);
    LLVMValueRef entered = LLVMBuildZExt(builder, called, state->word, "");
    LLVMBuildStore(builder, LLVMBuildAdd(builder, pending, entered, ""), state->actor_pending);
  }
}

/* llvm::CallingConv::Tail in the pinned LLVM SDK. The C enum omits it.
   tailcc permits different arities on the two sides of a musttail call. */
enum { cod_llvm_tail_cc = 18 };

static LLVMTypeRef cod_llvm_internal_type(const cod_llvm_construction *state, unsigned words) {
  LLVMTypeRef result = state->transfers ? LLVMVoidTypeInContext(state->session->context) : state->result;
  return LLVMFunctionType(result, state->word_parameters, words + state->transfers, false);
}

static bool cod_llvm_internal_entry(const cod_llvm_construction *state, LLVMValueRef function, uint64_t words) {
  return words <= state->argument_capacity &&
      LLVMGlobalGetValueType(function) == cod_llvm_internal_type(state, (unsigned)words);
}

/* The argument buffer has one extra position in a transfer graph.
   Native bridges keep their external signatures and supply a destination
   only on the internal edge. */
static LLVMValueRef cod_llvm_call_internal(cod_llvm_construction *state, LLVMValueRef function,
    LLVMValueRef *arguments, unsigned count, LLVMValueRef destination, bool transfer) {
  LLVMBuilderRef builder = state->session->builder;
  LLVMTypeRef type = cod_llvm_internal_type(state, count);
  if (!state->transfers) return LLVMBuildCall2(builder, type, function, arguments, count, "");
  memmove(arguments + 1, arguments, count * sizeof(*arguments));
  arguments[0] = destination;
  LLVMValueRef call = LLVMBuildCall2(builder, type, function, arguments, count + 1, "");
  LLVMSetInstructionCallConv(call, cod_llvm_tail_cc);
  if (transfer) {
    LLVMSetTailCallKind(call, LLVMTailCallKindMustTail);
    return LLVMBuildRetVoid(builder);
  }
  return LLVMBuildLoad2(builder, state->result, destination, "");
}

static bool cod_llvm_invoke_words(cod_llvm_construction *state, cod_llvm_command command) {
  const size_t slots = state->units[state->unit_index].slots;
  const bool transfer = command.opcode == COD_LLVM_TRANSFER || command.opcode == COD_LLVM_TRANSFER_HERE;
  if (transfer) {
    if (!state->transfers || state->current == state->program || command.b || command.c || command.d)
      return false;
  } else if (command.b >= slots || command.c >= slots || slots - command.c < 3 ||
             command.d != command.c + 1 || (command.b >= command.c && command.b - command.c < 3))
    return false;
  LLVMBuilderRef builder = state->session->builder;
  LLVMValueRef function;
  unsigned count = state->argument_count;
  if (command.opcode == COD_LLVM_INVOKE_HERE || command.opcode == COD_LLVM_TRANSFER_HERE) {
    if (command.a >= slots || count == state->argument_capacity) return false;
    LLVMValueRef descriptor = cod_llvm_read_word(state, command.a);
    LLVMValueRef address = LLVMBuildIntToPtr(builder, descriptor, state->pointer, "");
    LLVMValueRef entry = LLVMBuildLoad2(builder, state->word, address, "");
    function = LLVMBuildIntToPtr(builder, entry, state->pointer, "");
    memmove(state->arguments + 1, state->arguments, count * sizeof(*state->arguments));
    state->arguments[0] = descriptor;
    ++count;
  } else if (command.opcode == COD_LLVM_INVOKE_FUNCTION_VALUE) {
    if (command.a >= slots || count > 1) return false;
    function = cod_llvm_read_address(state, command.a);
  } else if (command.opcode == COD_LLVM_INVOKE_ACTION) {
    if (command.a >= slots || !state->action_table || count < 2) return false;
    LLVMValueRef tag = cod_llvm_read_word(state, command.a);
    if (state->action_lookup)
      function = LLVMBuildCall2(builder, LLVMGlobalGetValueType(state->action_lookup), state->action_lookup,
                                &tag, 1, "action.entry");
    else {
      LLVMValueRef indices[] = {cod_llvm_word(state, 0), tag};
      LLVMValueRef cell = LLVMBuildGEP2(builder, state->action_table_type, state->action_table, indices, 2, "");
      function = LLVMBuildLoad2(builder, state->pointer, cell, "action.entry");
    }
  } else {
    if (command.a >= state->function_count) return false;
    const cod_llvm_function *selected = &state->functions[command.a];
    if (!selected->value || selected->here_entry) return false;
    function = selected->value;
    if (!cod_llvm_internal_entry(state, function, count)) return false;
  }
  if (state->transfers && !transfer && !state->call_outcome) {
    LLVMBasicBlockRef current = LLVMGetInsertBlock(builder);
    LLVMValueRef first = LLVMGetFirstInstruction(state->entry);
    if (first) LLVMPositionBuilderBefore(builder, first);
    else LLVMPositionBuilderAtEnd(builder, state->entry);
    state->call_outcome = LLVMBuildAlloca(builder, state->result, "call.outcome");
    LLVMPositionBuilderAtEnd(builder, current);
  }
  LLVMValueRef destination = transfer ? LLVMGetParam(state->current, 0) : state->call_outcome;
  LLVMValueRef result = cod_llvm_call_internal(state, function, state->arguments, count, destination, transfer);
  state->argument_count = 0;
  if (transfer) return true;
  cod_llvm_write_call_result(state, result, command.b, command.c);
  return true;
}

/* Byte widths are also the unsigned shape tags. Signed enum bytes need
   signext at each C argument and a signed word after a successful load. */
enum { cod_native_signed_byte = 9 };

static LLVMAttributeRef cod_llvm_byte_extension(LLVMContextRef context, uint64_t shape) {
  const char *name = shape == cod_native_signed_byte ? "signext" : "zeroext";
  return LLVMCreateEnumAttribute(context, LLVMGetEnumAttributeKindForName(name, strlen(name)), 0);
}

static LLVMTypeRef cod_llvm_native_scalar(cod_llvm_construction *state, uint64_t width) {
  if (width == cod_native_signed_byte) width = 1;
  if (width != 1 && width != 4 && width != 8) return NULL;
  return LLVMIntTypeInContext(state->session->context, (unsigned)width * CHAR_BIT);
}

static LLVMValueRef cod_llvm_native_adapter(cod_llvm_construction *state, uint64_t index,
    const char *suffix, LLVMTypeRef result, LLVMTypeRef *parameters, unsigned arity) {
  const cod_llvm_command_unit *unit = &state->units[state->unit_index];
  const char stem[] = "cod_native_";
  const size_t suffix_size = strlen(suffix) + 1;
  if (!index || index > unit->literal_count) return NULL;
  const cod_llvm_literal_spelling name = unit->literals[index - 1];
  if (!name.bytes || !name.size || name.size > PTRDIFF_MAX - sizeof(stem) - suffix_size) return NULL;
  for (size_t i = 0; i < name.size; ++i) {
    const uint8_t ch = name.bytes[i];
    if (ch != '_' && (ch < 'a' || ch > 'z') && (ch < 'A' || ch > 'Z') &&
        (i == 0 || ch < '0' || ch > '9')) return NULL;
  }
  char *symbol = malloc(sizeof(stem) + name.size + suffix_size - 1);
  if (!symbol) return NULL;
  memcpy(symbol, stem, sizeof(stem) - 1);
  memcpy(symbol + sizeof(stem) - 1, name.bytes, name.size);
  memcpy(symbol + sizeof(stem) - 1 + name.size, suffix, suffix_size);
  LLVMModuleRef module = state->session->module;
  LLVMTypeRef signature = LLVMFunctionType(result, parameters, arity, false);
  LLVMValueRef function = LLVMGetNamedFunction(module, symbol);
  if (!function) function = LLVMAddFunction(module, symbol, signature);
  else if (LLVMGlobalGetValueType(function) != signature) function = NULL;
  free(symbol);
  return function;
}

typedef struct cod_llvm_entry_shape {
  unsigned inputs, arity;
  uint64_t result_width;
} cod_llvm_entry_shape;

static bool cod_llvm_entry_signature(const cod_llvm_command_unit *unit, size_t start,
    cod_llvm_command entry, cod_llvm_entry_shape *shape) {
  const uint64_t width = entry.d % 16, owners = entry.d / 16;
  if (entry.c > unit->count - start - 1 || entry.c > UINT_MAX || owners > UINT_MAX - entry.c ||
      (width && (entry.c + owners == UINT_MAX || (width != 1 && width != 4 && width != 8 && width != cod_native_signed_byte)))) return false;
  *shape = (cod_llvm_entry_shape){
    .inputs = (unsigned)entry.c, .arity = (unsigned)(entry.c + owners + (width != 0)), .result_width = width
  };
  return true;
}

static LLVMValueRef cod_llvm_entry_failure(cod_llvm_construction *state) {
  if (state->entry_failure) return state->entry_failure;
  LLVMContextRef context = state->session->context;
  LLVMBuilderRef builder = state->session->builder;
  LLVMTypeRef result = LLVMVoidTypeInContext(context);
  LLVMTypeRef types[3 + COD_LLVM_MAX_BOUNDS_WORDS] = {state->word, state->word, state->pointer};
  for (unsigned i = 0; i < state->bounds_words; ++i) types[3 + i] = state->word;
  LLVMValueRef function = LLVMAddFunction(state->session->module, "cod.entry.failure",
      LLVMFunctionType(result, types, 3 + state->bounds_words, false));
  LLVMSetLinkage(function, LLVMInternalLinkage);
  state->entry_failure = function;
  state->current = function;
  LLVMBasicBlockRef entry = LLVMAppendBasicBlockInContext(context, function, "entry");
  LLVMBasicBlockRef exception = LLVMAppendBasicBlockInContext(context, function, "exception");
  LLVMBasicBlockRef transfer = LLVMAppendBasicBlockInContext(context, function, "transfer");
  LLVMValueRef category = LLVMGetParam(function, 0);
  LLVMValueRef site = LLVMGetParam(function, 1);
  LLVMValueRef owner = state->owned_outcomes ? LLVMGetParam(function, 2) : NULL;
  LLVMPositionBuilderAtEnd(builder, entry);
  LLVMBuildCondBr(builder, LLVMBuildIsNotNull(builder, category, ""), exception, transfer);
  LLVMPositionBuilderAtEnd(builder, exception);
  cod_llvm_bounds bounds;
  for (unsigned i = 0; i < COD_LLVM_MAX_BOUNDS_WORDS; ++i)
    bounds.words[i] = i < state->bounds_words ? LLVMGetParam(function, 3 + i) : cod_llvm_word(state, 0);
  cod_llvm_report_uncaught(state, category, site, owner, bounds, true, NULL);
  LLVMPositionBuilderAtEnd(builder, transfer);
  cod_llvm_dispose_exception(state, owner);
  LLVMValueRef message = LLVMBuildGlobalStringPtr(builder, "protected completion escaped its supplying call", "");
  cod_llvm_runtime_call(state, "cod_lang_fail", result, &state->pointer, &message, 1);
  LLVMBuildUnreachable(builder);
  return function;
}

static bool cod_llvm_build_entry(cod_llvm_construction *state, size_t start, cod_llvm_command entry,
    cod_llvm_entry_shape shape) {
  const cod_llvm_command_unit *unit = &state->units[state->unit_index];
  if (entry.b >= state->function_count) return false;
  const cod_llvm_function *body = &state->functions[entry.b];
  if (!body->value || body->unit != state->unit_index || body->here_entry ||
      !cod_llvm_internal_entry(state, body->value, shape.inputs)) return false;
  for (unsigned i = 0; i < shape.inputs; ++i) {
    const cod_llvm_command input = cod_llvm_word_record(unit->records, start + 1 + i);
    if (input.opcode != COD_LLVM_NATIVE_ENTRY_PARAMETER || input.b || input.c || input.d) return false;
    LLVMTypeRef type;
    if (input.a == 32) type = LLVMFloatTypeInContext(state->session->context);
    else if (input.a == 64) type = LLVMDoubleTypeInContext(state->session->context);
    else type = input.a ? cod_llvm_native_scalar(state, input.a) : state->pointer;
    if (!type) return false;
    state->native_parameters[i] = type;
  }
  for (unsigned i = shape.inputs; i < shape.arity; ++i) state->native_parameters[i] = state->pointer;
  LLVMContextRef context = state->session->context;
  LLVMBuilderRef builder = state->session->builder;
  LLVMValueRef bridge = cod_llvm_native_adapter(state, entry.a, "_entry_body", LLVMVoidTypeInContext(context),
      state->native_parameters, shape.arity);
  if (!bridge || LLVMCountBasicBlocks(bridge)) return false;
  LLVMValueRef failure = cod_llvm_entry_failure(state);
  LLVMBasicBlockRef start_block = LLVMAppendBasicBlockInContext(context, bridge, "entry");
  LLVMBasicBlockRef completed = LLVMAppendBasicBlockInContext(context, bridge, "completed");
  LLVMBasicBlockRef escaped = LLVMAppendBasicBlockInContext(context, bridge, "escaped");
  LLVMBasicBlockRef finish = LLVMAppendBasicBlockInContext(context, bridge, "finish.history");
  LLVMBasicBlockRef returned = LLVMAppendBasicBlockInContext(context, bridge, "returned");
  LLVMPositionBuilderAtEnd(builder, start_block);
  LLVMTypeRef flag = LLVMInt1TypeInContext(context);
  LLVMValueRef nested = LLVMBuildLoad2(builder, flag, state->entry_active, "");
  LLVMBuildStore(builder, LLVMConstInt(flag, 1, false), state->entry_active);
  for (unsigned i = 0; i < shape.inputs; ++i) {
    LLVMValueRef input = LLVMGetParam(bridge, i);
    LLVMTypeRef type = state->native_parameters[i];
    if (type == LLVMInt8TypeInContext(context)) {
      const uint64_t shape_code = cod_llvm_word_record(unit->records, start + 1 + i).a;
      LLVMAddAttributeAtIndex(bridge, i + 1, cod_llvm_byte_extension(context, shape_code));
      state->arguments[i] = shape_code == cod_native_signed_byte ? LLVMBuildSExt(builder, input, state->word, "")
                                                                 : LLVMBuildZExt(builder, input, state->word, "");
      continue;
    }
    const bool binary32 = type == LLVMFloatTypeInContext(context);
    if (binary32 || type == LLVMDoubleTypeInContext(context))
      state->arguments[i] = cod_llvm_float_word(state, input, binary32);
    else
      state->arguments[i] = type == state->pointer ? LLVMBuildPtrToInt(builder, input, state->word, "")
          : type == state->word ? input : LLVMBuildZExt(builder, input, state->word, "");
  }
  LLVMValueRef destination = state->transfers ? LLVMBuildAlloca(builder, state->result, "entry.outcome") : NULL;
  LLVMValueRef outcome = cod_llvm_call_internal(state, body->value, state->arguments, shape.inputs, destination, false);
  if (state->actor_outcomes) {
    LLVMBasicBlockRef without_actor_completion = LLVMAppendBasicBlockInContext(context, bridge, "bridge.outcome");
    LLVMBasicBlockRef actor_escape = LLVMAppendBasicBlockInContext(context, bridge, "bridge.actor.escape");
    LLVMValueRef reason = LLVMBuildExtractValue(builder, outcome, cod_llvm_actor_field(state), "");
    LLVMBuildCondBr(builder, reason, actor_escape, without_actor_completion);
    LLVMPositionBuilderAtEnd(builder, actor_escape);
    if (state->owned_outcomes) cod_llvm_dispose_exception(state, LLVMBuildExtractValue(builder, outcome, 4, ""));
    LLVMValueRef message = LLVMBuildGlobalStringPtr(builder, "Actor completion escaped its command", "");
    cod_llvm_runtime_call(state, "cod_lang_fail", LLVMVoidTypeInContext(context), &state->pointer, &message, 1);
    LLVMBuildUnreachable(builder);
    LLVMPositionBuilderAtEnd(builder, without_actor_completion);
  }
  LLVMValueRef category = LLVMBuildExtractValue(builder, outcome, 1, "");
  LLVMValueRef target = LLVMBuildExtractValue(builder, outcome, 3, "");
  LLVMValueRef abrupt = LLVMBuildOr(builder, LLVMBuildIsNotNull(builder, category, ""),
      LLVMBuildIsNotNull(builder, target, ""), "");
  LLVMBuildCondBr(builder, abrupt, escaped, completed);
  LLVMPositionBuilderAtEnd(builder, escaped);
  LLVMValueRef failure_args[3 + COD_LLVM_MAX_BOUNDS_WORDS] = {
    category, LLVMBuildExtractValue(builder, outcome, 2, ""),
    state->owned_outcomes ? LLVMBuildExtractValue(builder, outcome, 4, "") : LLVMConstNull(state->pointer)
  };
  for (unsigned i = 0; i < state->bounds_words; ++i)
    failure_args[3 + i] = cod_llvm_result_bounds(state, outcome, i);
  LLVMBuildCall2(builder, LLVMGlobalGetValueType(failure), failure, failure_args, 3 + state->bounds_words, "");
  LLVMBuildUnreachable(builder);
  LLVMPositionBuilderAtEnd(builder, completed);
  if (shape.result_width) {
    LLVMValueRef value = LLVMBuildExtractValue(builder, outcome, 0, "");
    LLVMTypeRef type = cod_llvm_native_scalar(state, shape.result_width);
    if (type != state->word) value = LLVMBuildTrunc(builder, value, type, "");
    LLVMBuildStore(builder, value, LLVMGetParam(bridge, shape.arity - 1));
  }
  LLVMBuildStore(builder, nested, state->entry_active);
  LLVMBuildCondBr(builder, nested, returned, finish);
  LLVMPositionBuilderAtEnd(builder, finish);
  cod_llvm_finish_exception_history(state);
  LLVMBuildBr(builder, returned);
  LLVMPositionBuilderAtEnd(builder, returned);
  LLVMBuildRetVoid(builder);
  return true;
}

static bool cod_llvm_native_argument(cod_llvm_construction *state, cod_llvm_command command) {
  const size_t slots = state->units[state->unit_index].slots;
  if (command.a >= slots || command.c || command.d ||
      state->argument_count == state->argument_capacity || !state->native_parameters) return false;
  LLVMTypeRef type = command.b ? cod_llvm_native_scalar(state, command.b) : state->pointer;
  if (!type) return false;
  LLVMValueRef value = command.b ? cod_llvm_read_word(state, command.a) : cod_llvm_read_address(state, command.a);
  if (command.b && command.b != 8) value = LLVMBuildTrunc(state->session->builder, value, type, "");
  state->native_arguments = true;
  state->native_parameters[state->argument_count] = type;
  state->arguments[state->argument_count++] = value;
  return true;
}

static bool cod_llvm_invoke_native(cod_llvm_construction *state, cod_llvm_command command, size_t index) {
  const size_t slots = state->units[state->unit_index].slots;
  const bool construct = command.opcode == COD_LLVM_NATIVE_CONSTRUCT;
  if (command.c >= slots || (construct && (command.b || command.d)) ||
      (!command.d && command.b) || (command.d && (command.b >= slots || command.b == command.c))) return false;
  LLVMBuilderRef builder = state->session->builder;
  LLVMContextRef context = state->session->context;
  LLVMValueRef output = NULL;
  LLVMTypeRef output_type = NULL;
  unsigned count = state->argument_count;
  if (command.d) {
    output_type = cod_llvm_native_scalar(state, command.d);
    if (!output_type || count == state->argument_capacity || !state->native_parameters) return false;
    output = cod_llvm_allocate_words(state, 1);
    state->native_parameters[count] = state->pointer;
    state->arguments[count++] = output;
  }
  LLVMTypeRef status_type = LLVMInt32TypeInContext(context);
  LLVMValueRef adapter = cod_llvm_native_adapter(state, command.a, construct ? "_construct" : "_call",
      status_type, state->native_parameters, count);
  if (!adapter) return false;
  LLVMValueRef status = LLVMBuildCall2(builder, LLVMGlobalGetValueType(adapter), adapter, state->arguments, count, "");
  /* The contiguous argument records retain the distinction erased by LLVM i8. */
  if (state->argument_count > index) return false;
  for (unsigned i = 0; i < state->argument_count; ++i)
    if (state->native_parameters[i] == LLVMInt8TypeInContext(context)) {
      const cod_llvm_command input = cod_llvm_word_record(state->units[state->unit_index].records,
          index - state->argument_count + i);
      if (input.opcode != COD_LLVM_NATIVE_ARGUMENT) return false;
      LLVMAttributeRef extension = cod_llvm_byte_extension(context, input.b);
      LLVMAddAttributeAtIndex(adapter, i + 1, extension);
      LLVMAddCallSiteAttribute(status, i + 1, extension);
    }
  state->argument_count = 0;
  state->native_arguments = false;
  cod_llvm_write_word(state, command.c, LLVMBuildZExt(builder, status, state->word, ""));
  if (output) {
    LLVMBasicBlockRef success = LLVMAppendBasicBlockInContext(context, state->current, "native.result");
    LLVMBasicBlockRef done = LLVMAppendBasicBlockInContext(context, state->current, "native.complete");
    LLVMBuildCondBr(builder, LLVMBuildICmp(builder, LLVMIntEQ, status, LLVMConstNull(status_type), ""), success, done);
    LLVMPositionBuilderAtEnd(builder, success);
    LLVMValueRef value = LLVMBuildLoad2(builder, output_type, output, "");
    if (command.d == cod_native_signed_byte) value = LLVMBuildSExt(builder, value, state->word, "");
    else if (command.d != 8) value = LLVMBuildZExt(builder, value, state->word, "");
    cod_llvm_write_word(state, command.b, value);
    LLVMBuildBr(builder, done);
    LLVMPositionBuilderAtEnd(builder, done);
  }
  return true;
}

/* The adapter has matched a regional view to the outbound selection.
   Native offers use a private header; regional offers already have one. */
static LLVMValueRef cod_llvm_native_here_bridge(cod_llvm_construction *state,
    LLVMTypeRef frame, unsigned offers, LLVMTypeRef feedback, unsigned width, bool managed) {
  LLVMContextRef context = state->session->context;
  LLVMModuleRef module = state->session->module;
  LLVMBuilderRef builder = state->session->builder;
  LLVMTypeRef status_type = LLVMInt32TypeInContext(context);
  const LLVMTypeRef pointer = state->pointer;
  char name[64];
  snprintf(name, sizeof(name), "cod.native.here.%u.%u%s", offers, width, managed ? ".regional" : "");
  LLVMValueRef shim = LLVMGetNamedFunction(module, name);
  if (shim) return shim;
  LLVMValueRef *arguments = calloc((size_t)offers + 1 + state->transfers, sizeof(*arguments));
  if (!arguments) return NULL;
  LLVMTypeRef parameters[] = {pointer, pointer, pointer};
  shim = LLVMAddFunction(module, name, LLVMFunctionType(status_type, parameters, 3, false));
  LLVMSetLinkage(shim, LLVMInternalLinkage);

  LLVMBasicBlockRef caller = LLVMGetInsertBlock(builder);
  LLVMPositionBuilderAtEnd(builder, LLVMAppendBasicBlockInContext(context, shim, "entry"));
  LLVMValueRef saved = LLVMGetParam(shim, 0);
  LLVMValueRef views = LLVMGetParam(shim, 1);
  LLVMValueRef descriptor = LLVMBuildLoad2(builder, state->word,
      LLVMBuildStructGEP2(builder, frame, saved, 0, ""), "");
  LLVMValueRef owner = LLVMBuildLoad2(builder, state->word,
      LLVMBuildStructGEP2(builder, frame, saved, 2, ""), "");
  LLVMValueRef entry = LLVMBuildLoad2(builder, state->word,
      LLVMBuildIntToPtr(builder, descriptor, pointer, ""), "");
  arguments[0] = descriptor;
  if (managed) {
    LLVMTypeRef fields[] = {pointer, state->word, pointer, state->word, state->word};
    LLVMTypeRef view = LLVMStructTypeInContext(context, fields, 5, false);
    LLVMValueRef offset = LLVMBuildLoad2(builder, state->word,
        LLVMBuildStructGEP2(builder, view, views, 3, ""), "");
    arguments[1] = LLVMBuildSub(builder, offset, cod_llvm_word(state, 2 * sizeof(uint64_t)), "");
  } else {
    LLVMTypeRef native_fields[] = {pointer, state->word};
    LLVMTypeRef loan_fields[] = {state->word, state->word, pointer, state->word};
    LLVMTypeRef native_view = LLVMStructTypeInContext(context, native_fields, 2, false);
    LLVMTypeRef loan_view = LLVMStructTypeInContext(context, loan_fields, 4, false);
    for (unsigned i = 0; i < offers; ++i) {
      LLVMValueRef index = cod_llvm_word(state, i);
      LLVMValueRef input = LLVMBuildGEP2(builder, native_view, views, &index, 1, "");
      LLVMValueRef loan = LLVMBuildAlloca(builder, loan_view, "");
      LLVMValueRef base = LLVMBuildLoad2(builder, pointer,
          LLVMBuildStructGEP2(builder, native_view, input, 0, ""), "");
      LLVMValueRef count = LLVMBuildLoad2(builder, state->word,
          LLVMBuildStructGEP2(builder, native_view, input, 1, ""), "");
      LLVMBuildStore(builder, count, LLVMBuildStructGEP2(builder, loan_view, loan, 0, ""));
      LLVMBuildStore(builder, cod_llvm_word(state, 0), LLVMBuildStructGEP2(builder, loan_view, loan, 1, ""));
      LLVMBuildStore(builder, base, LLVMBuildStructGEP2(builder, loan_view, loan, 2, ""));
      LLVMBuildStore(builder, owner, LLVMBuildStructGEP2(builder, loan_view, loan, 3, ""));
      arguments[i + 1] = LLVMBuildPtrToInt(builder, loan, state->word, "");
    }
  }
  LLVMValueRef destination = state->transfers ? LLVMBuildAlloca(builder, state->result, "here.outcome") : NULL;
  LLVMValueRef result = cod_llvm_call_internal(state, LLVMBuildIntToPtr(builder, entry, pointer, ""),
      arguments, offers + 1, destination, false);
  free(arguments);
  LLVMValueRef category = LLVMBuildExtractValue(builder, result, 1, "");
  LLVMValueRef target = LLVMBuildExtractValue(builder, result, 3, "");
  LLVMValueRef abrupt = LLVMBuildOr(builder, LLVMBuildIsNotNull(builder, category, ""),
      LLVMBuildIsNotNull(builder, target, ""), "");
  LLVMBasicBlockRef protected = LLVMAppendBasicBlockInContext(context, shim, "protected");
  LLVMBasicBlockRef normal = LLVMAppendBasicBlockInContext(context, shim, "normal");
  LLVMBuildCondBr(builder, abrupt, protected, normal);
  LLVMPositionBuilderAtEnd(builder, protected);
  LLVMBuildStore(builder, result, LLVMBuildStructGEP2(builder, frame, saved, 1, ""));
  LLVMBuildRet(builder, LLVMConstInt(status_type, 1, false));
  LLVMPositionBuilderAtEnd(builder, normal);
  LLVMValueRef value = LLVMBuildExtractValue(builder, result, 0, "");
  LLVMBuildStore(builder, LLVMBuildIntCast2(builder, value, feedback, false, ""), LLVMGetParam(shim, 2));
  LLVMBuildRet(builder, LLVMConstNull(status_type));
  LLVMPositionBuilderAtEnd(builder, caller);
  return shim;
}

enum { native_here_tail = 4 };
static const uint64_t native_here_managed_flag = UINT64_C(1) << 63;

static bool cod_llvm_invoke_native_here(cod_llvm_construction *state, cod_llvm_command command) {
  enum { call_category = 3, call_site = 4, step_protected = 1, step_invalid = 2 };
  const size_t slots = state->units[state->unit_index].slots;
  const bool managed = (command.d & native_here_managed_flag) != 0;
  const uint64_t shape = command.d & ~native_here_managed_flag;
  const uint64_t offers = shape / 16, width = shape % 16;
  LLVMTypeRef feedback = cod_llvm_native_scalar(state, width);
  const unsigned inputs = state->argument_count;
  if (!feedback || !offers || offers >= state->argument_capacity || command.b >= slots ||
      command.c >= slots || !inputs || !state->native_arguments ||
      state->argument_capacity - inputs < native_here_tail ||
      (managed && (offers != 1 || inputs != 2))) return false;
  const unsigned count = inputs + native_here_tail;
  for (unsigned i = 0; i < inputs; ++i)
    if (state->native_parameters[i] != state->pointer) return false;
  for (unsigned i = inputs; i < count; ++i) state->native_parameters[i] = state->pointer;
  LLVMContextRef context = state->session->context;
  LLVMBuilderRef builder = state->session->builder;
  LLVMTypeRef status_type = LLVMInt32TypeInContext(context);
  LLVMValueRef adapter = cod_llvm_native_adapter(state, command.a, "_call", status_type, state->native_parameters, count);
  if (!adapter) return false;
  LLVMTypeRef fields[] = {state->word, state->result, state->word};
  LLVMTypeRef frame = LLVMStructTypeInContext(context, fields, 3, false);
  LLVMValueRef handle = state->arguments[0];
  LLVMValueRef shim = cod_llvm_native_here_bridge(state, frame, (unsigned)offers, feedback, (unsigned)width, managed);
  if (!shim) return false;
  LLVMValueRef saved = cod_llvm_allocate_words(state, 2 + cod_llvm_bounds_field(state) + state->bounds_words);
  LLVMBuildStore(builder, cod_llvm_read_word(state, command.c),
      LLVMBuildStructGEP2(builder, frame, saved, 0, ""));
  LLVMValueRef owner_word = cod_llvm_word(state, 1);
  LLVMValueRef owner = LLVMBuildLoad2(builder, state->word,
      LLVMBuildGEP2(builder, state->word, handle, &owner_word, 1, ""), "");
  LLVMBuildStore(builder, owner, LLVMBuildStructGEP2(builder, frame, saved, 2, ""));
  LLVMValueRef step = cod_llvm_allocate_words(state, 1);
  LLVMBuildStore(builder, LLVMConstInt(status_type, step_invalid, false), step);
  LLVMValueRef output = cod_llvm_allocate_words(state, 1);
  state->arguments[inputs] = shim;
  state->arguments[inputs + 1] = saved;
  state->arguments[inputs + 2] = step;
  state->arguments[inputs + 3] = output;
  LLVMValueRef status = LLVMBuildCall2(builder, LLVMGlobalGetValueType(adapter), adapter, state->arguments, count, "");
  LLVMValueRef completion = LLVMBuildLoad2(builder, status_type, step, "");
  state->argument_count = 0;
  state->native_arguments = false;

  LLVMBasicBlockRef protected = LLVMAppendBasicBlockInContext(context, state->current, "native.here.protected");
  LLVMBasicBlockRef ordinary = LLVMAppendBasicBlockInContext(context, state->current, "native.here.ordinary");
  LLVMBasicBlockRef normal = LLVMAppendBasicBlockInContext(context, state->current, "native.here.value");
  LLVMBasicBlockRef invalid = LLVMAppendBasicBlockInContext(context, state->current, "native.here.invalid");
  LLVMBasicBlockRef done = LLVMAppendBasicBlockInContext(context, state->current, "native.here.complete");
  LLVMValueRef is_protected = LLVMBuildICmp(builder, LLVMIntEQ, completion,
      LLVMConstInt(status_type, step_protected, false), "");
  LLVMBuildCondBr(builder, is_protected, protected, ordinary);
  LLVMPositionBuilderAtEnd(builder, protected);
  LLVMValueRef protected_result = LLVMBuildLoad2(builder, state->result,
      LLVMBuildStructGEP2(builder, frame, saved, 1, ""), "");
  LLVMBuildBr(builder, done);

  LLVMPositionBuilderAtEnd(builder, ordinary);
  LLVMValueRef ready = LLVMBuildAnd(builder, LLVMBuildIsNull(builder, completion, ""),
      LLVMBuildIsNull(builder, status, ""), "");
  LLVMBuildCondBr(builder, ready, normal, invalid);
  LLVMPositionBuilderAtEnd(builder, normal);
  LLVMValueRef value = LLVMBuildLoad2(builder, feedback, output, "");
  value = LLVMBuildIntCast2(builder, value, state->word, false, "");
  LLVMValueRef normal_result = LLVMBuildInsertValue(builder, LLVMConstNull(state->result), value, 0, "");
  LLVMBuildBr(builder, done);
  LLVMPositionBuilderAtEnd(builder, invalid);
  LLVMValueRef invalid_result = LLVMBuildInsertValue(builder, LLVMConstNull(state->result),
      cod_llvm_word(state, COD_LLVM_INVALID_NATIVE_CATEGORY), 1, "");
  invalid_result = LLVMBuildInsertValue(builder, invalid_result, cod_llvm_read_word(state, call_site), 2, "");
  LLVMBuildBr(builder, done);

  LLVMPositionBuilderAtEnd(builder, done);
  LLVMValueRef result = LLVMBuildPhi(builder, state->result, "");
  LLVMValueRef results[] = {protected_result, normal_result, invalid_result};
  LLVMBasicBlockRef predecessors[] = {protected, normal, invalid};
  LLVMAddIncoming(result, results, predecessors, 3);
  cod_llvm_write_call_result(state, result, command.b, call_category);
  return true;
}

/* The CoD command planner stores the stable chain head in word zero. */
static LLVMValueRef cod_llvm_span(cod_llvm_construction *state, uint64_t anchor) {
  _Static_assert(sizeof(cod_lang_lexical_span) <= COD_RUNTIME_LEXICAL_SPAN_WORDS * sizeof(uint64_t),
                 "lexical span must fit the anchor");
  _Static_assert(_Alignof(cod_lang_lexical_span) <= _Alignof(uint64_t), "lexical span exceeds word alignment");
  LLVMValueRef offset = cod_llvm_word(state, 1);
  return LLVMBuildGEP2(state->session->builder, state->word, cod_llvm_read_address(state, anchor),
                       &offset, 1, "lexical.span");
}

static bool cod_llvm_construct_region(cod_llvm_construction *state, cod_llvm_command command) {
  LLVMBuilderRef builder = state->session->builder;
  const uint64_t a = command.a, b = command.b, c = command.c, d = command.d;
  const size_t slots = state->units[state->unit_index].slots;
  if (a >= slots) return false;
  cod_llvm_supply_exception_site(state);
  switch (command.opcode) {
    case COD_LLVM_REGION_ACQUIRE: {
      if (b >= slots || c || d) return false;
      LLVMTypeRef types[] = {state->word};
      LLVMValueRef args[] = {cod_llvm_read_word(state, b)};
      LLVMValueRef owner = cod_llvm_runtime_call(state, "cod_lang_region_acquire", state->pointer, types, args, 1);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, owner, state->word, ""));
      return true;
    }
    case COD_LLVM_REGION_ACQUIRE_GROWABLE:
    case COD_LLVM_REGION_ACQUIRE_WORKSPACE: {
      const bool workspace = command.opcode == COD_LLVM_REGION_ACQUIRE_WORKSPACE;
      if (a + 1 >= slots || b >= slots || c >= slots || (workspace ? d != 0 : d >= slots)) return false;
      LLVMValueRef owner = cod_llvm_allocate_words(state, 1);
      LLVMBuildStore(builder, LLVMConstNull(state->pointer), owner);
      LLVMValueRef status;
      if (workspace) {
        LLVMTypeRef types[] = {state->word, state->word, state->pointer};
        LLVMValueRef args[] = {cod_llvm_read_word(state, b), cod_llvm_read_word(state, c), owner};
        status = cod_llvm_runtime_call(state, "cod_lang_region_acquire_workspace", state->word, types, args, 3);
      } else {
        LLVMTypeRef types[] = {state->word, state->word, state->word, state->pointer};
        LLVMValueRef args[] = {cod_llvm_read_word(state, b), cod_llvm_read_word(state, c), cod_llvm_read_word(state, d), owner};
        status = cod_llvm_runtime_call(state, "cod_lang_region_acquire_growable", state->word, types, args, 4);
      }
      cod_llvm_write_word(state, a, status);
      LLVMValueRef acquired = LLVMBuildLoad2(builder, state->pointer, owner, "");
      cod_llvm_write_word(state, a + 1, LLVMBuildPtrToInt(builder, acquired, state->word, ""));
      return true;
    }
    case COD_LLVM_GRAPH_ACQUIRE: {
      if (slots < 5 || a >= slots - 1 || b > slots - 5 || c > 1 || d > slots || (c && d)) return false;
      LLVMValueRef owner = cod_llvm_allocate_words(state, 1);
      LLVMBuildStore(builder, LLVMConstNull(state->pointer), owner);
      LLVMValueRef hint = cod_llvm_read_word(state, b);
      LLVMValueRef limit = cod_llvm_read_word(state, b + 1);
      LLVMValueRef width = cod_llvm_read_word(state, b + 2);
      LLVMValueRef root_size = cod_llvm_read_word(state, b + 3);
      LLVMValueRef root_align = cod_llvm_read_word(state, b + 4);
      LLVMValueRef status;
      if (d) {
        LLVMTypeRef types[] = {state->pointer, state->word, state->word, state->word,
                               state->word, state->word, state->pointer};
        LLVMValueRef path = cod_llvm_text_bytes(state, cod_llvm_read_address(state, d - 1));
        LLVMValueRef args[] = {path, hint, limit, width, root_size, root_align, owner};
        status = cod_llvm_runtime_call(state, "cod_lang_dbmr_region_acquire", state->word, types, args, 7);
      } else {
        LLVMTypeRef types[] = {state->word, state->word, state->word, state->word,
                               state->word, state->word, state->pointer};
        LLVMValueRef args[] = {hint, limit, width, root_size, root_align, cod_llvm_word(state, c), owner};
        status = cod_llvm_runtime_call(state, "cod_lang_graph_region_acquire", state->word, types, args, 7);
      }
      cod_llvm_write_word(state, a, status);
      LLVMValueRef acquired = LLVMBuildLoad2(builder, state->pointer, owner, "");
      cod_llvm_write_word(state, a + 1, LLVMBuildPtrToInt(builder, acquired, state->word, ""));
      return true;
    }
    case COD_LLVM_GRAPH_WIDTH:
    case COD_LLVM_GRAPH_ROOT: {
      if (b >= slots || c || d) return false;
      LLVMTypeRef types[] = {state->pointer};
      LLVMValueRef args[] = {cod_llvm_read_address(state, b)};
      const char *name = command.opcode == COD_LLVM_GRAPH_WIDTH ? "cod_lang_graph_region_ptr_bits"
                                                               : "cod_lang_graph_region_root_offset";
      cod_llvm_write_word(state, a, cod_llvm_runtime_call(state, name, state->word, types, args, 1));
      return true;
    }
    case COD_LLVM_REGION_SINGLETON: {
      if (b >= slots) return false;
      LLVMTypeRef types[] = {state->pointer, state->word, state->word};
      LLVMValueRef args[] = {cod_llvm_read_address(state, b), cod_llvm_word(state, c), cod_llvm_word(state, d)};
      LLVMValueRef offset = cod_llvm_runtime_call(state, "cod_lang_region_singleton", state->word, types, args, 3);
      cod_llvm_write_word(state, a, offset);
      return true;
    }
    case COD_LLVM_REGION_RESERVE:
    case COD_LLVM_LEXICAL_SPAN_RESERVE: {
      if (b >= slots || c >= slots || !d || d > _Alignof(max_align_t) || (d & (d - 1))) return false;
      const bool span = command.opcode == COD_LLVM_LEXICAL_SPAN_RESERVE;
      LLVMTypeRef types[] = {state->pointer, state->word, state->word};
      LLVMValueRef args[] = {
        span ? cod_llvm_span(state, b) : cod_llvm_read_address(state, b),
        cod_llvm_read_word(state, c), cod_llvm_word(state, d)
      };
      const char *callee = span ? "cod_lang_lexical_span_reserve" : "cod_lang_region_reserve";
      LLVMValueRef offset = cod_llvm_runtime_call(state, callee, state->word, types, args, 3);
      cod_llvm_write_word(state, a, offset);
      return true;
    }
    case COD_LLVM_REGION_ADDRESS:
    case COD_LLVM_LEXICAL_SPAN_ADDRESS: {
      if (b >= slots || c >= slots || d >= slots) return false;
      const bool span = command.opcode == COD_LLVM_LEXICAL_SPAN_ADDRESS;
      LLVMTypeRef types[] = {state->pointer, state->word, state->word};
      LLVMValueRef args[] = {
        span ? cod_llvm_span(state, b) : cod_llvm_read_address(state, b),
        cod_llvm_read_word(state, c), cod_llvm_read_word(state, d)
      };
      const char *callee = span ? "cod_lang_lexical_span_address" : "cod_lang_region_address";
      LLVMValueRef address = cod_llvm_runtime_call(state, callee, state->pointer, types, args, 3);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, address, state->word, ""));
      return true;
    }
    case COD_LLVM_REGION_LOCATOR: {
      if (b >= slots || c >= slots || d >= slots) return false;
      LLVMValueRef base_word;
      if (d) {
        base_word = cod_llvm_read_word(state, d);
      } else {
        LLVMTypeRef types[] = {state->pointer, state->word, state->word};
        LLVMValueRef zero = cod_llvm_word(state, 0);
        LLVMValueRef args[] = {cod_llvm_read_address(state, b), zero, zero};
        LLVMValueRef base = cod_llvm_runtime_call(state, "cod_lang_region_address", state->pointer, types, args, 3);
        base_word = LLVMBuildPtrToInt(builder, base, state->word, "");
      }
      cod_llvm_write_word(state, a, LLVMBuildSub(builder, cod_llvm_read_word(state, c), base_word, ""));
      return true;
    }
    case COD_LLVM_REGION_RELEASE: {
      if (b || c || d) return false;
      LLVMTypeRef types[] = {state->pointer};
      LLVMValueRef args[] = {cod_llvm_read_address(state, a)};
      cod_llvm_write_word(state, a, cod_llvm_word(state, 0));
      cod_llvm_runtime_call(state, "cod_lang_region_release",
                            LLVMVoidTypeInContext(state->session->context), types, args, 1);
      return true;
    }
    case COD_LLVM_MANAGER_CURRENT: {
      if (a >= slots || b >= slots || c || d) return false;
      LLVMValueRef owner = cod_llvm_read_address(state, b);
      LLVMValueRef scope = cod_llvm_runtime_call(state, "cod_lang_region_current_manager",
          state->pointer, &state->pointer, &owner, 1);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, scope, state->word, ""));
      return true;
    }
    case COD_LLVM_MANAGER_INSTALL: {
      if (a >= slots || b >= slots || c >= slots || d >= slots) return false;
      LLVMValueRef saved = cod_llvm_allocate_words(state, 2);
      LLVMTypeRef types[] = {state->pointer, state->pointer, state->word, state->word};
      LLVMValueRef args[] = {
        cod_llvm_read_address(state, b), saved, cod_llvm_read_word(state, c), cod_llvm_read_word(state, d)
      };
      cod_llvm_runtime_call(state, "cod_lang_region_install_manager",
                            LLVMVoidTypeInContext(state->session->context), types, args, 4);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, saved, state->word, ""));
      return true;
    }
    case COD_LLVM_MANAGER_RESTORE: {
      if (a >= slots || b >= slots || c || d) return false;
      LLVMTypeRef types[] = {state->pointer, state->pointer};
      LLVMValueRef args[] = {cod_llvm_read_address(state, a), cod_llvm_read_address(state, b)};
      cod_llvm_runtime_call(state, "cod_lang_region_restore_manager",
                            LLVMVoidTypeInContext(state->session->context), types, args, 2);
      return true;
    }
    case COD_LLVM_LEXICAL_SPAN_WIDTH: {
      if ((b != 32 && b != 64) || c || d) return false;
      LLVMTypeRef byte = LLVMInt8TypeInContext(state->session->context);
      LLVMValueRef offset = cod_llvm_word(state,
          offsetof(cod_lang_lexical_span, storage) + offsetof(cod_region_storage, graph_ptr_bits));
      LLVMValueRef field = LLVMBuildGEP2(builder, byte, cod_llvm_span(state, a), &offset, 1, "");
      LLVMBuildStore(builder, LLVMConstInt(byte, b, false), field);
      return true;
    }
    case COD_LLVM_LEXICAL_SPAN_RELEASE: {
      if (b || c || d) return false;
      LLVMValueRef span = cod_llvm_span(state, a);
      cod_llvm_runtime_call(state, "cod_lang_lexical_span_release",
                            LLVMVoidTypeInContext(state->session->context), &state->pointer, &span, 1);
      return true;
    }
    default:
      return false;
  }
}

static bool cod_llvm_dbmr_literal(const cod_llvm_command_unit *unit, uint64_t index, cod_llvm_dbmr_text *out) {
  if (!index || index > unit->literal_count || !unit->literals) return false;
  const cod_llvm_literal_spelling item = unit->literals[index - 1];
  if (!item.bytes || !item.size) return false;
  *out = (cod_llvm_dbmr_text){(const char *)item.bytes, item.size};
  return true;
}

static bool cod_llvm_dbmr_scalar_name(const cod_llvm_command_unit *unit, uint64_t index, cod_llvm_dbmr_text *out) {
  const uint64_t builtin = UINT64_C(1) << 63;
  if (index < builtin) return cod_llvm_dbmr_literal(unit, index, out);
  static const char *const names[] = {"bool", "UInt8", "UInt32", "UInt64", "Int32", "Int64", "Float32", "Float64"};
  const uint64_t ordinal = index - builtin;
  if (!ordinal || ordinal > sizeof(names) / sizeof(*names)) return false;
  const char *name = names[ordinal - 1];
  *out = (cod_llvm_dbmr_text){name, strlen(name)};
  return true;
}

static int cod_llvm_dbmr_compare_members(const void *left, const void *right) {
  const cod_llvm_dbmr_text a = ((const cod_llvm_dbmr_member *)left)->name;
  const cod_llvm_dbmr_text b = ((const cod_llvm_dbmr_member *)right)->name;
  const int prefix = memcmp(a.bytes, b.bytes, a.length < b.length ? a.length : b.length);
  return prefix ? prefix : (a.length > b.length) - (a.length < b.length);
}

static int cod_llvm_dbmr_compare_choices(const void *left, const void *right) {
  const uint64_t a = ((const cod_llvm_dbmr_action_choice *)left)->tag;
  const uint64_t b = ((const cod_llvm_dbmr_action_choice *)right)->tag;
  return (a > b) - (a < b);
}

static bool cod_llvm_dbmr_shape_records(const cod_llvm_construction *state, const cod_llvm_command_unit *unit,
    size_t *at, size_t end, size_t count, cod_llvm_dbmr_shape *shape, cod_llvm_dbmr_shape *wide,
    cod_llvm_dbmr_field *fields, cod_llvm_dbmr_field *wide_fields, cod_llvm_dbmr_member *members,
    cod_llvm_dbmr_action_choice *choices) {
  if (end - *at < 2) return false;
  cod_llvm_command head = cod_llvm_word_record(unit->records, (*at)++);
  cod_llvm_command geometry = cod_llvm_word_record(unit->records, (*at)++);
  if (head.opcode != COD_LLVM_DBMR_SHAPE || geometry.opcode != COD_LLVM_DBMR_GEOMETRY ||
      head.a > CHAR_MAX || head.d > 1 || head.c > end - *at) return false;
  if (cod_llvm_dbmr_action((char)head.a) && head.b >= (UINT64_C(1) << 63)) {
    static const char *const contracts[] = {"proc ()", "proc () from (@print)"};
    const uint64_t contract = head.b - (UINT64_C(1) << 63);
    if (contract >= sizeof(contracts) / sizeof(*contracts)) return false;
    shape->name = (cod_llvm_dbmr_text){contracts[contract], strlen(contracts[contract])};
  } else if (head.a == 'S' ? !cod_llvm_dbmr_scalar_name(unit, head.b, &shape->name)
                           : !cod_llvm_dbmr_literal(unit, head.b, &shape->name)) return false;
  shape->kind = (char)head.a;
  shape->backed = head.d != 0;
  shape->bytes = geometry.a;
  shape->alignment = geometry.b;
  shape->count = (size_t)head.c;
  const bool record = cod_llvm_dbmr_record(shape->kind);
  const bool brand = cod_llvm_dbmr_brand(shape->kind);
  const bool array = shape->kind == 'A';
  const bool action = cod_llvm_dbmr_action(shape->kind);
  uint64_t action_arity = 0;
  if (brand && (shape->count || shape->backed)) return false;
  if (array && (shape->count || !shape->backed)) return false;
  if (action) {
    if (!choices || shape->backed || *at == end) return false;
    cod_llvm_command definition = cod_llvm_word_record(unit->records, (*at)++);
    const bool unary = shape->kind == 'U';
    if (definition.opcode != COD_LLVM_DBMR_ACTION_CONTRACT || definition.a != (unary ? 3 : 2) ||
        definition.b >= count || (unary ? definition.c >= count : definition.c != 0) || definition.d) return false;
    action_arity = definition.a;
    shape->axis = (size_t)definition.c;
    shape->element = (size_t)definition.b;
    shape->actions = choices;
  } else if (record || shape->kind == 'E' || brand || array) {
    if (*at == end) return false;
    cod_llvm_command definition = cod_llvm_word_record(unit->records, (*at)++);
    if (definition.opcode != COD_LLVM_DBMR_DEFINITION || definition.d ||
        !cod_llvm_dbmr_literal(unit, definition.a, &shape->module)) return false;
    if (array) {
      if (definition.b >= count || definition.c >= count) return false;
      shape->axis = (size_t)definition.b;
      shape->element = (size_t)definition.c;
    } else if (definition.c) return false;
    else if (shape->kind == 'E' || brand) {
      if (!cod_llvm_dbmr_scalar_name(unit, definition.b, &shape->backing)) return false;
      shape->members = members;
    } else {
      if (definition.b) return false;
      shape->fields = fields;
    }
  } else if (shape->kind != 'S' || shape->count || shape->backed) return false;
  if (shape->count > end - *at) return false;
  *wide = *shape;
  wide->bytes = geometry.c;
  wide->alignment = geometry.d;
  if (record) wide->fields = wide_fields;
  for (size_t i = 0; i < shape->count; ++i) {
    cod_llvm_command value = cod_llvm_word_record(unit->records, (*at)++);
    if (record) {
      if (value.opcode != COD_LLVM_DBMR_FIELD || value.d / 16 >= count || (value.d & 3) == 3 ||
          !cod_llvm_dbmr_literal(unit, value.a, &fields[i].name)) return false;
      fields[i].target = (size_t)(value.d / 16);
      fields[i].storage = "VRP"[value.d & 3];
      fields[i].access = value.d & 4 ? 'C' : 'M';
      fields[i].binding = value.d & 8 ? 'F' : 'V';
      fields[i].offset = value.b;
      wide_fields[i] = fields[i];
      wide_fields[i].offset = value.c;
    } else if (action) {
      if (value.opcode != COD_LLVM_DBMR_ACTION_CHOICE || value.a >= state->function_count ||
          value.b >= count || value.c || value.d) return false;
      const cod_llvm_function *entry = &state->functions[value.a];
      if (entry->action_tag < cod_llvm_stable_action_bit || !cod_llvm_internal_entry(state, entry->value, action_arity))
        return false;
      choices[i] = (cod_llvm_dbmr_action_choice){.tag = entry->action_tag, .receiver = (size_t)value.b};
    } else {
      if (value.opcode != COD_LLVM_DBMR_MEMBER || value.d ||
          !cod_llvm_dbmr_literal(unit, value.a, &members[i].name) ||
          !cod_llvm_dbmr_literal(unit, value.b, &members[i].canonical)) return false;
      members[i].code = value.c;
    }
  }
  if (shape->kind == 'E' && shape->count > 1)
    qsort(members, shape->count, sizeof(*members), cod_llvm_dbmr_compare_members);
  if (action && shape->count > 1)
    qsort(choices, shape->count, sizeof(*choices), cod_llvm_dbmr_compare_choices);
  return true;
}

static bool cod_llvm_dbmr_schema_records(cod_llvm_construction *state, const cod_llvm_command_unit *unit,
                                        size_t at, cod_llvm_command begin) {
  if (state->current || state->argument_count || begin.a != state->dbmr_schema_count ||
      begin.a >= state->dbmr_schema_capacity || begin.d > 1 || !begin.b ||
      begin.b > begin.c / 2 || begin.c > unit->count - at ||
      begin.b > PTRDIFF_MAX / (2 * sizeof(cod_llvm_dbmr_shape)) ||
      begin.c > PTRDIFF_MAX / (2 * sizeof(cod_llvm_dbmr_field)) ||
      begin.c > PTRDIFF_MAX / sizeof(cod_llvm_dbmr_member)) return false;
  const size_t count = (size_t)begin.b, capacity = (size_t)begin.c;
  size_t end = at + capacity;
  size_t identity_count = count;
  const cod_llvm_command profile = cod_llvm_word_record(unit->records, end - 1);
  const bool actions = profile.opcode == COD_LLVM_DBMR_ACTION_PROFILE;
  const bool tagged = begin.d || actions;
  if (actions) {
    if (!profile.a || profile.a > count || profile.b || profile.c || profile.d ||
        capacity > PTRDIFF_MAX / sizeof(cod_llvm_dbmr_action_choice) || count > (capacity - 1) / 2) return false;
    identity_count = (size_t)profile.a;
    --end;
  }
  cod_llvm_dbmr_shape *shapes = calloc(count * 2, sizeof(*shapes));
  cod_llvm_dbmr_field *fields = calloc(capacity * 2, sizeof(*fields));
  cod_llvm_dbmr_member *members = calloc(capacity, sizeof(*members));
  cod_llvm_dbmr_action_choice *choices = actions ? calloc(capacity, sizeof(*choices)) : NULL;
  bool ready = false;
  if (shapes && fields && members && (!actions || choices)) {
    size_t used = 0;
    bool parsed = true;
    for (size_t i = 0; parsed && i < count; ++i) {
      parsed = cod_llvm_dbmr_shape_records(state, unit, &at, end, count, &shapes[i], &shapes[i + count],
          fields + used, fields + capacity + used, members + used, choices ? choices + used : NULL);
      used += shapes[i].count;
    }
    if (parsed && at == end && shapes[0].kind == 'R') {
      LLVMModuleRef module = state->session->module;
      if ((*LLVMGetTarget(module) && *LLVMGetDataLayoutStr(module)) || cod_llvm_configure_object_target(module)) {
        LLVMValueRef narrow = cod_llvm_emit_dbmr_schema_profile(module, 32, shapes, count, identity_count, tagged);
        LLVMValueRef wide = cod_llvm_emit_dbmr_schema_profile(module, 64, shapes + count, count, identity_count, tagged);
        if (narrow && wide) {
          state->dbmr_schemas[state->dbmr_schema_count++] = (cod_llvm_dbmr_descriptors){narrow, wide};
          ready = true;
        }
      }
    }
  }
  free(choices);
  free(members);
  free(fields);
  free(shapes);
  return ready;
}

static LLVMValueRef cod_llvm_dbmr_select(cod_llvm_construction *state, uint64_t schema, LLVMValueRef width) {
  LLVMBuilderRef builder = state->session->builder;
  const cod_llvm_dbmr_descriptors *descriptors = &state->dbmr_schemas[schema];
  LLVMValueRef selected = LLVMBuildICmp(builder, LLVMIntEQ, width, cod_llvm_word(state, 32), "");
  return LLVMBuildSelect(builder, selected, descriptors->narrow, descriptors->wide, "");
}

static inline bool cod_llvm_construct_command(cod_llvm_construction *state, cod_llvm_command command, size_t index) {
  LLVMBuilderRef builder = state->session->builder;
  const uint64_t a = command.a, b = command.b, c = command.c, d = command.d;
  const cod_llvm_command_unit *unit = &state->units[state->unit_index];
  const size_t slots = unit->slots;
  if (state->argument_count) {
    if (state->native_arguments) {
      if (command.opcode != COD_LLVM_NATIVE_ARGUMENT && command.opcode != COD_LLVM_NATIVE_CALL &&
          command.opcode != COD_LLVM_NATIVE_CONSTRUCT && command.opcode != COD_LLVM_NATIVE_HERE_CALL) return false;
    } else if (command.opcode != COD_LLVM_ARGUMENT &&
               command.opcode != COD_LLVM_TRANSFER && command.opcode != COD_LLVM_TRANSFER_HERE &&
               command.opcode != COD_LLVM_INVOKE && command.opcode != COD_LLVM_INVOKE_HERE &&
               command.opcode != COD_LLVM_INVOKE_ACTION && command.opcode != COD_LLVM_INVOKE_FUNCTION_VALUE) return false;
  }
  if (command.opcode == COD_LLVM_DECLARE || command.opcode == COD_LLVM_EXCEPTION_NAME ||
      command.opcode == COD_LLVM_NATIVE_ENTRY || command.opcode == COD_LLVM_NATIVE_ENTRY_PARAMETER) return true;
  if (command.opcode == COD_LLVM_BEGIN) {
    if (a >= state->function_count) return false;
    cod_llvm_function *function = &state->functions[a];
    if (!function->value || function->unit != state->unit_index || function->begun) return false;
    state->current = function->value;
    state->call_outcome = NULL;
    if (!cod_llvm_local_block(state, b) || LLVMGetEntryBasicBlock(state->current) != state->blocks[b]) return false;
    function->begun = true;
    --state->functions_to_begin;
    state->entry = state->blocks[b];
    memset(state->slots, 0, slots * sizeof(*state->slots));
    LLVMClearInsertionPosition(builder);
    return true;
  }
  if (command.opcode == COD_LLVM_POSITION) {
    if (!cod_llvm_local_block(state, a) || LLVMGetFirstInstruction(state->blocks[a])) return false;
    LLVMPositionBuilderAtEnd(builder, state->blocks[a]);
    if (state->owned_outcomes && state->blocks[a] == state->entry)
      cod_llvm_write_word(state, COD_LLVM_PENDING_EXCEPTION_OWNER, cod_llvm_word(state, 0));
    if (state->blocks[a] == state->entry) {
      for (unsigned word = 0; word < state->bounds_words; ++word) {
        cod_llvm_write_word(state, COD_LLVM_PENDING_BOUNDS + word, cod_llvm_word(state, 0));
        cod_llvm_write_word(state, COD_LLVM_CALL_BOUNDS + word, cod_llvm_word(state, 0));
      }
    }
    if (state->actor_outcomes && state->blocks[a] == state->entry) {
      LLVMTypeRef flag = LLVMInt1TypeInContext(state->session->context);
      state->actor_pending = LLVMBuildAlloca(builder, state->word, "actor.completion.pending");
      state->actor_called = LLVMBuildAlloca(builder, flag, "actor.completion.called");
      LLVMBuildStore(builder, cod_llvm_word(state, 0), state->actor_pending);
      LLVMBuildStore(builder, LLVMConstNull(flag), state->actor_called);
    }
    if (state->entry_active && state->current == state->program && state->blocks[a] == state->entry)
      LLVMBuildStore(builder, LLVMConstInt(LLVMInt1TypeInContext(state->session->context), 1, false),
          state->entry_active);
    return true;
  }
  LLVMBasicBlockRef current = LLVMGetInsertBlock(builder);
  if (!current || LLVMGetBasicBlockTerminator(current)) return false;

  switch (command.opcode) {
    case COD_LLVM_UNREACHABLE:
      if (a || b || c || d) return false;
      LLVMBuildUnreachable(builder);
      return true;
    case COD_LLVM_HOST_PROCESS_EXIT: {
      if (a >= slots || b || c || d) return false;
      LLVMTypeRef status_type = LLVMInt32TypeInContext(state->session->context);
      LLVMValueRef status = LLVMBuildTrunc(builder, cod_llvm_read_word(state, a), status_type, "");
      cod_llvm_emit_process_exit(state, status);
      return true;
    }
    case COD_LLVM_JUMP:
      if (!cod_llvm_local_block(state, a)) return false;
      LLVMBuildBr(builder, state->blocks[a]);
      return true;
    case COD_LLVM_BRANCH_EQUAL:
      if (a >= slots || !cod_llvm_local_block(state, c) || !cod_llvm_local_block(state, d)) return false;
      LLVMBuildCondBr(builder, LLVMBuildICmp(builder, LLVMIntEQ, cod_llvm_read_word(state, a),
          cod_llvm_word(state, b), ""), state->blocks[c], state->blocks[d]);
      return true;
    case COD_LLVM_BRANCH_CATCHABLE: {
      if (a >= slots || !cod_llvm_local_block(state, b) || !cod_llvm_local_block(state, c)) return false;
      LLVMValueRef category = cod_llvm_read_word(state, a);
      LLVMValueRef failed = LLVMBuildICmp(builder, LLVMIntNE, category, cod_llvm_word(state, 0), "");
      LLVMValueRef language_exception = LLVMBuildICmp(builder, LLVMIntULT, category,
          cod_llvm_word(state, COD_LLVM_FIRST_FATAL_CATEGORY), "");
      LLVMBuildCondBr(builder, LLVMBuildAnd(builder, failed, language_exception, ""), state->blocks[b], state->blocks[c]);
      return true;
    }
    case COD_LLVM_WORD:
      if (a >= slots) return false;
      cod_llvm_write_word(state, a, cod_llvm_word(state, b));
      return true;
    case COD_LLVM_SOURCE_SITE: {
      /* An imported initializer carries the one-based ordinary unit of
         its definition. Published dependencies precede their callers. */
      if (a >= slots || c > state->unit_index) return false;
      uint64_t base = state->site_base;
      size_t producer = c ? (size_t)c - 1 : state->unit_index;
      if (b > state->units[producer].source_size) return false;
      for (size_t i = state->unit_index; i > producer; --i)
        base -= state->units[i - 1].source_size + UINT64_C(1);
      cod_llvm_write_word(state, a, cod_llvm_word(state, base + b));
      return true;
    }
    case COD_LLVM_HOST_ARGUMENTS: {
      if (!state->host_argv) return false;
      LLVMValueRef owner = LLVMBuildLoad2(builder, state->pointer, state->host_arguments, "");
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, owner, state->word, ""));
      return true;
    }
    case COD_LLVM_HOST_ARGUMENT_COUNT: {
      if (!state->host_argv || a >= slots || b >= slots || c || d) return false;
      LLVMValueRef owner = cod_llvm_read_address(state, b);
      LLVMValueRef count = cod_llvm_runtime_call(state, "cod_lang_host_arguments_count",
          state->word, &state->pointer, &owner, 1);
      cod_llvm_write_word(state, a, count);
      return true;
    }
    case COD_LLVM_HOST_ARGUMENT_AT: {
      if (!state->host_argv || a >= slots || b >= slots || c >= slots || d) return false;
      LLVMTypeRef types[] = {state->pointer, state->word};
      LLVMValueRef args[] = {cod_llvm_read_address(state, b), cod_llvm_read_word(state, c)};
      LLVMValueRef text = cod_llvm_runtime_call(state, "cod_lang_host_arguments_at",
          state->pointer, types, args, 2);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, text, state->word, ""));
      return true;
    }
    case COD_LLVM_HOST_PATH: {
      if (!state->host_arguments || a >= slots || !cod_llvm_host_path_selector(b) || c || d)
        return false;
      LLVMTypeRef selector_type = LLVMInt32TypeInContext(state->session->context);
      LLVMTypeRef types[] = {state->pointer, selector_type};
      LLVMValueRef args[] = {LLVMBuildLoad2(builder, state->pointer, state->host_arguments, ""),
                            LLVMConstInt(selector_type, b, false)};
      LLVMValueRef text = cod_llvm_runtime_call(state, "cod_lang_host_path", state->pointer, types, args, 2);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, text, state->word, ""));
      return true;
    }
    case COD_LLVM_HOST_WORKING_DIRECTORY: {
      if (a >= slots || b >= slots || a == b || c || d) return false;
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef integer = LLVMInt32TypeInContext(state->session->context);
      LLVMTypeRef types[] = {state->pointer, state->pointer};
      LLVMValueRef result = cod_llvm_allocate_words(state, 1);
      LLVMBuildStore(builder, LLVMConstNull(state->pointer), result);
      LLVMValueRef args[] = {cod_llvm_read_address(state, a), result};
      LLVMValueRef status = cod_llvm_runtime_call(state, "cod_lang_lexical_working_directory", integer, types, args, 2);
      LLVMValueRef unavailable = LLVMBuildICmp(builder, LLVMIntEQ, status,
          LLVMConstInt(integer, COD_WORKING_DIRECTORY_UNAVAILABLE, false), "");
      LLVMValueRef text = LLVMBuildLoad2(builder, state->pointer, result, "");
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, text, state->word, ""));
      cod_llvm_write_word(state, b, LLVMBuildZExt(builder, unavailable, state->word, ""));
      return true;
    }
    case COD_LLVM_ACTOR_COMPLETION: {
      if (!state->actor_outcomes || a >= slots || b > COD_LLVM_ACTOR_CALLED || c || d) return false;
      LLVMTypeRef flag = LLVMInt1TypeInContext(state->session->context);
      if (b == COD_LLVM_ACTOR_REQUEST) {
        if (a) return false;
        LLVMValueRef pending = LLVMBuildLoad2(builder, state->word, state->actor_pending, "");
        LLVMBuildStore(builder, LLVMBuildAdd(builder, pending, cod_llvm_word(state, 1), ""),
            state->actor_pending);
      } else if (b == COD_LLVM_ACTOR_PENDING) {
        cod_llvm_write_word(state, a, LLVMBuildLoad2(builder, state->word, state->actor_pending, ""));
      } else {
        LLVMValueRef called = LLVMBuildLoad2(builder, flag, state->actor_called, "");
        cod_llvm_write_word(state, a, LLVMBuildZExt(builder, called, state->word, ""));
      }
      return true;
    }
    case COD_LLVM_ALLOCATE_WORDS:
      if (a >= slots || b == 0 || b > PTRDIFF_MAX / sizeof(uint64_t)) return false;
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, cod_llvm_allocate_words(state, b), state->word, ""));
      return true;
    case COD_LLVM_DEFER_RECORD: {
      if (a >= slots || b == 0 || b > SIZE_MAX / sizeof(uint64_t) || c >= slots || a == c || d)
        return false;
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef types[] = {state->word, state->pointer};
      LLVMValueRef args[] = {cod_llvm_word(state, b * sizeof(uint64_t)), cod_llvm_slot(state, c)};
      LLVMValueRef record = cod_llvm_runtime_call(state, "cod_lang_defer_allocate",
          state->pointer, types, args, 2);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, record, state->word, ""));
      return true;
    }
    case COD_LLVM_DEFER_FREE: {
      if (a >= slots || b || c || d) return false;
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef types[] = {state->pointer};
      LLVMValueRef args[] = {cod_llvm_read_address(state, a)};
      cod_llvm_runtime_call(state, "cod_lang_defer_free", LLVMVoidTypeInContext(state->session->context), types, args, 1);
      return true;
    }
    case COD_LLVM_OFFSET_ADDRESS: {
      if (a >= slots || b >= slots || d > 1 || c > PTRDIFF_MAX / (d ? 1 : sizeof(uint64_t))) return false;
      LLVMTypeRef unit = d ? LLVMInt8TypeInContext(state->session->context) : state->word;
      LLVMValueRef base = cod_llvm_read_address(state, b);
      LLVMValueRef offset = cod_llvm_word(state, c);
      LLVMValueRef address = LLVMBuildGEP2(builder, unit, base, &offset, 1, "");
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, address, state->word, ""));
      return true;
    }
    case COD_LLVM_EXCEPTION_ACQUIRE:
    case COD_LLVM_EXCEPTION_ROOT:
    case COD_LLVM_EXCEPTION_STORAGE:
    case COD_LLVM_EXCEPTION_LOAD:
    case COD_LLVM_EXCEPTION_STORE:
    case COD_LLVM_EXCEPTION_MOVE:
    case COD_LLVM_EXCEPTION_RELEASE:
    case COD_LLVM_DEFER_AGGREGATE:
    case COD_LLVM_DEFER_RETAIN:
      return cod_llvm_construct_exception(state, command);
    case COD_LLVM_REGION_EXTENT_ALIGNMENT: {
      if (a >= slots || b >= slots || c || d) return false;
      const uint64_t guarantee = _Alignof(max_align_t);
      LLVMValueRef offset = cod_llvm_read_word(state, b);
      LLVMValueRef remainder = LLVMBuildAnd(builder, offset, cod_llvm_word(state, guarantee - 1), "");
      LLVMValueRef aligned = LLVMBuildICmp(builder, LLVMIntEQ, remainder, cod_llvm_word(state, 0), "");
      LLVMValueRef lower = LLVMBuildAnd(builder, offset, LLVMBuildNeg(builder, offset, ""), "");
      LLVMValueRef alignment = LLVMBuildSelect(builder, aligned, cod_llvm_word(state, guarantee), lower, "");
      cod_llvm_write_word(state, a, alignment);
      return true;
    }
    case COD_LLVM_REGION_ACQUIRE:
    case COD_LLVM_REGION_ACQUIRE_GROWABLE:
    case COD_LLVM_REGION_ACQUIRE_WORKSPACE:
    case COD_LLVM_GRAPH_ACQUIRE:
    case COD_LLVM_GRAPH_WIDTH:
    case COD_LLVM_GRAPH_ROOT:
    case COD_LLVM_REGION_SINGLETON:
    case COD_LLVM_REGION_RESERVE:
    case COD_LLVM_REGION_ADDRESS:
    case COD_LLVM_REGION_RELEASE:
    case COD_LLVM_REGION_LOCATOR:
    case COD_LLVM_MANAGER_CURRENT:
    case COD_LLVM_MANAGER_INSTALL:
    case COD_LLVM_MANAGER_RESTORE:
    case COD_LLVM_LEXICAL_SPAN_RESERVE:
    case COD_LLVM_LEXICAL_SPAN_ADDRESS:
    case COD_LLVM_LEXICAL_SPAN_RELEASE:
    case COD_LLVM_LEXICAL_SPAN_WIDTH:
      return cod_llvm_construct_region(state, command);
    case COD_LLVM_COPY_BYTES: {
      if (a >= slots || b >= slots || c >= slots || d) return false;
      LLVMBuildMemCpy(builder, cod_llvm_read_address(state, a), 1, cod_llvm_read_address(state, b), 1,
          cod_llvm_read_word(state, c));
      return true;
    }
    case COD_LLVM_ADVANCE_BYTES: {
      if (a >= slots || b >= slots || c >= slots || d > PTRDIFF_MAX) return false;
      LLVMTypeRef byte = LLVMInt8TypeInContext(state->session->context);
      LLVMValueRef index = cod_llvm_read_word(state, c);
      if (d > 1) index = LLVMBuildMul(builder, index, cod_llvm_word(state, d), "");
      LLVMValueRef address = LLVMBuildGEP2(builder, byte, cod_llvm_read_address(state, b), &index, 1, "");
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, address, state->word, ""));
      return true;
    }
    case COD_LLVM_LOAD_BYTE:
    case COD_LLVM_STORE_BYTE:
    case COD_LLVM_LOAD_U32:
    case COD_LLVM_STORE_U32: {
      if (a >= slots || b >= slots || c || d) return false;
      const bool byte = command.opcode == COD_LLVM_LOAD_BYTE || command.opcode == COD_LLVM_STORE_BYTE;
      LLVMTypeRef type = LLVMIntTypeInContext(state->session->context, byte ? 8 : 32);
      if (command.opcode == COD_LLVM_LOAD_BYTE || command.opcode == COD_LLVM_LOAD_U32) {
        LLVMValueRef value = LLVMBuildLoad2(builder, type, cod_llvm_read_address(state, b), "");
        cod_llvm_write_word(state, a, LLVMBuildZExt(builder, value, state->word, ""));
      } else {
        LLVMValueRef value = LLVMBuildTrunc(builder, cod_llvm_read_word(state, b), type, "");
        LLVMBuildStore(builder, value, cod_llvm_read_address(state, a));
      }
      return true;
    }
    case COD_LLVM_NEGATE_WORD: {
      if (a >= slots || b >= slots || d >= slots || (c != 0 && c != 32 && c != 64)) return false;
      LLVMValueRef input = cod_llvm_read_word(state, b);
      LLVMValueRef status = cod_llvm_word(state, 0);
      LLVMValueRef result;
      if (c == 0) {
        LLVMValueRef minimum = cod_llvm_word(state, UINT64_C(1) << 63);
        LLVMValueRef overflow = LLVMBuildICmp(builder, LLVMIntEQ, input, minimum, "");
        status = LLVMBuildSelect(builder, overflow, cod_llvm_word(state, cod_llvm_fatal_category(COD_LLVM_FAULT_I64_SUBTRACT)),
                                 status, "");
        result = LLVMBuildNeg(builder, input, "");
      } else {
        LLVMContextRef context = state->session->context;
        LLVMTypeRef bits = c == 32 ? LLVMInt32TypeInContext(context) : state->word;
        LLVMTypeRef real = c == 32 ? LLVMFloatTypeInContext(context) : LLVMDoubleTypeInContext(context);
        if (c == 32) input = LLVMBuildTrunc(builder, input, bits, "");
        LLVMValueRef negated = LLVMBuildFNeg(builder, LLVMBuildBitCast(builder, input, real, ""), "");
        result = LLVMBuildBitCast(builder, negated, bits, "");
        if (c == 32) result = LLVMBuildZExt(builder, result, state->word, "");
      }
      cod_llvm_write_word(state, a, result);
      cod_llvm_write_word(state, d, status);
      return true;
    }
    case COD_LLVM_SIGN_EXTEND_I32: {
      if (a >= slots || b >= slots || c || d) return false;
      LLVMTypeRef type = LLVMInt32TypeInContext(state->session->context);
      LLVMValueRef bits = LLVMBuildTrunc(builder, cod_llvm_read_word(state, b), type, "");
      cod_llvm_write_word(state, a, LLVMBuildSExt(builder, bits, state->word, ""));
      return true;
    }
    case COD_LLVM_ADVANCE_WORDS: {
      if (a >= slots || b >= slots || c >= slots || d == 0 || d > PTRDIFF_MAX / sizeof(uint64_t)) return false;
      LLVMValueRef base = cod_llvm_read_address(state, b);
      LLVMValueRef index = cod_llvm_read_word(state, c);
      LLVMValueRef offset = LLVMBuildMul(builder, index, cod_llvm_word(state, d), "");
      LLVMValueRef address = LLVMBuildGEP2(builder, state->word, base, &offset, 1, "");
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, address, state->word, ""));
      return true;
    }
    case COD_LLVM_ARRAY_DATA: {
      if (a >= slots || b >= slots || c || d) return false;
      LLVMValueRef header = cod_llvm_read_address(state, b);
      LLVMValueRef data = cod_llvm_array_data(state, header);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, data, state->word, ""));
      return true;
    }
    case COD_LLVM_LEXICAL_EXTENT: {
      if (a >= slots || b >= slots || c >= slots) return false;
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef types[] = {state->pointer, state->word, state->word};
      LLVMValueRef args[] = {
        cod_llvm_read_address(state, c), cod_llvm_read_word(state, b), cod_llvm_word(state, d ? d : sizeof(uint64_t))
      };
      LLVMValueRef storage = cod_llvm_runtime_call(state, "cod_lang_lexical_extent_allocate",
          state->pointer, types, args, 3);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, storage, state->word, ""));
      return true;
    }
    case COD_LLVM_REFERENCE_SYMBOL_ADDRESS: {
      if (a >= slots || b == 0 || b == UINT64_MAX || c == UINT64_MAX) return false;
      LLVMModuleRef module = state->session->module;
      char name[64];
      int length = snprintf(name, sizeof(name), "cod.reference.%" PRIu64 ".%" PRIu64, b, c);
      if (length < 0 || (size_t)length >= sizeof(name)) return false;
      LLVMValueRef cell = LLVMGetNamedGlobal(module, name);
      if (!cell) {
        LLVMTypeRef pair = LLVMArrayType2(state->word, 2);
        cell = LLVMAddGlobal(module, pair, name);
        LLVMSetLinkage(cell, LLVMInternalLinkage);
        LLVMSetThreadLocalMode(cell, LLVMGeneralDynamicTLSModel);
        LLVMSetInitializer(cell, LLVMConstNull(pair));
      }
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, cell, state->word, ""));
      return true;
    }
    case COD_LLVM_TEXT_LITERAL: {
      if (a >= slots) return false;
      LLVMValueRef text = cod_llvm_text_literal(state, b, c, d);
      if (!text) return false;
      cod_llvm_write_word(state, a, LLVMConstPtrToInt(text, state->word));
      return true;
    }
    case COD_LLVM_TEXT_SIZE:
      if (a >= slots || b >= slots) return false;
      cod_llvm_write_word(state, a, cod_llvm_text_size(state, cod_llvm_read_address(state, b)));
      return true;
    case COD_LLVM_TEXT_BYTE: {
      if (a >= slots || b >= slots || c >= slots) return false;
      LLVMTypeRef byte = LLVMInt8TypeInContext(state->session->context);
      LLVMValueRef data = cod_llvm_text_bytes(state, cod_llvm_read_address(state, b));
      LLVMValueRef index = cod_llvm_read_word(state, c);
      LLVMValueRef address = LLVMBuildGEP2(builder, byte, data, &index, 1, "");
      LLVMValueRef value = LLVMBuildLoad2(builder, byte, address, "");
      cod_llvm_write_word(state, a, LLVMBuildZExt(builder, value, state->word, ""));
      return true;
    }
    case COD_LLVM_READ_TEXT_SCALAR: {
      if (a >= slots || b >= slots || c >= slots || d > 1) return false;
      LLVMTypeRef types[] = {state->pointer, state->word, state->word};
      LLVMValueRef args[] = {
        cod_llvm_read_address(state, b), cod_llvm_read_word(state, c), LLVMConstInt(state->word, d, 0)
      };
      LLVMValueRef value = cod_llvm_runtime_call(state, "cod_lang_read_text_scalar", state->word, types, args, 3);
      cod_llvm_write_word(state, a, value);
      return true;
    }
    case COD_LLVM_TEXT_SLICE: {
      if (a >= slots || b >= slots || c >= slots || d >= slots || a == c) return false;
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef integer = LLVMInt32TypeInContext(state->session->context);
      LLVMTypeRef types[] = {state->pointer, state->pointer, state->word, state->word, state->pointer};
      LLVMValueRef result = cod_llvm_allocate_words(state, 1);
      LLVMBuildStore(builder, LLVMConstNull(state->pointer), result);
      LLVMValueRef args[] = {
        cod_llvm_read_address(state, a), cod_llvm_read_address(state, b),
        cod_llvm_read_word(state, c), cod_llvm_read_word(state, d), result
      };
      LLVMValueRef status = cod_llvm_runtime_call(state, "cod_lang_lexical_text_slice", integer, types, args, 5);
      LLVMValueRef invalid = LLVMBuildICmp(builder, LLVMIntEQ, status, LLVMConstInt(integer, COD_TEXT_SLICE_INVALID, 0), "");
      LLVMValueRef text = LLVMBuildLoad2(builder, state->pointer, result, "");
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, text, state->word, ""));
      cod_llvm_write_word(state, c, LLVMBuildZExt(builder, invalid, state->word, ""));
      return true;
    }
    case COD_LLVM_TEXT_CONTAINS_NUL: {
      if (a >= slots || b >= slots) return false;
      LLVMTypeRef integer = LLVMInt32TypeInContext(state->session->context);
      LLVMTypeRef types[] = {state->pointer, integer, state->word};
      LLVMValueRef text = cod_llvm_read_address(state, b);
      LLVMValueRef args[] = {cod_llvm_text_bytes(state, text), LLVMConstNull(integer), cod_llvm_text_size(state, text)};
      LLVMValueRef found = cod_llvm_runtime_call(state, "memchr", state->pointer, types, args, 3);
      LLVMValueRef contains = LLVMBuildIsNotNull(builder, found, "");
      cod_llvm_write_word(state, a, LLVMBuildZExt(builder, contains, state->word, ""));
      return true;
    }
    case COD_LLVM_TEXT_ALLOCATE: {
      if (a >= slots || b >= slots || c >= slots || d > 1) return false;
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef types[] = {state->pointer, state->pointer};
      LLVMValueRef args[] = {cod_llvm_read_address(state, c), cod_llvm_read_address(state, b)};
      const char *name = d ? "cod_lang_lexical_builder_finish" : "cod_lang_lexical_text_create";
      LLVMValueRef text = cod_llvm_runtime_call(state, name, state->pointer, types, args, 2);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, text, state->word, ""));
      return true;
    }
    case COD_LLVM_REGION_TEXT_CREATE:
    case COD_LLVM_REGION_BUILDER_FINISH: {
      if (slots < 2 || a >= slots - 1 || b >= slots || c >= slots || d > slots) return false;
      LLVMValueRef result = cod_llvm_allocate_words(state, 1);
      LLVMBuildStore(builder, LLVMConstNull(state->pointer), result);
      LLVMValueRef owner = cod_llvm_read_address(state, b);
      LLVMValueRef source = cod_llvm_read_address(state, c);
      LLVMValueRef status;
      if (command.opcode == COD_LLVM_REGION_BUILDER_FINISH) {
        if (d) return false;
        LLVMTypeRef types[] = {state->pointer, state->pointer, state->pointer};
        LLVMValueRef args[] = {owner, source, result};
        status = cod_llvm_runtime_call(state, "cod_lang_region_builder_finish", state->word, types, args, 3);
      } else {
        LLVMTypeRef types[] = {state->pointer, state->pointer, state->pointer, state->pointer};
        LLVMValueRef source_owner = d ? cod_llvm_read_address(state, d - 1) : LLVMConstNull(state->pointer);
        LLVMValueRef args[] = {owner, source, source_owner, result};
        status = cod_llvm_runtime_call(state, "cod_lang_region_text_create", state->word, types, args, 4);
      }
      cod_llvm_write_word(state, a, status);
      LLVMValueRef address = LLVMBuildLoad2(builder, state->pointer, result, "");
      cod_llvm_write_word(state, a + 1, LLVMBuildPtrToInt(builder, address, state->word, ""));
      return true;
    }
    case COD_LLVM_DBMR_OPEN: {
      if (slots < 2 || a >= slots - 1 || b >= slots || c >= slots || d >= state->dbmr_schema_count) return false;
      cod_llvm_supply_exception_site(state);
      LLVMValueRef result = cod_llvm_allocate_words(state, 1);
      LLVMBuildStore(builder, LLVMConstNull(state->pointer), result);
      LLVMTypeRef types[] = {state->pointer, state->word, state->pointer, state->pointer};
      LLVMValueRef width = cod_llvm_read_word(state, c);
      LLVMValueRef file = cod_llvm_text_bytes(state, cod_llvm_read_address(state, b));
      LLVMValueRef args[] = {file, width, cod_llvm_dbmr_select(state, d, width), result};
      LLVMValueRef status = cod_llvm_runtime_call(state, "cod_lang_dbmr_open", state->word, types, args, 4);
      cod_llvm_write_word(state, a, status);
      LLVMValueRef owner = LLVMBuildLoad2(builder, state->pointer, result, "");
      cod_llvm_write_word(state, a + 1, LLVMBuildPtrToInt(builder, owner, state->word, ""));
      return true;
    }
    case COD_LLVM_DBMR_PUBLISH: {
      if (a >= slots || b >= slots || c >= slots || d >= state->dbmr_schema_count) return false;
      cod_llvm_supply_exception_site(state);
      LLVMValueRef owner = cod_llvm_read_address(state, b);
      LLVMValueRef width = cod_llvm_runtime_call(state, "cod_lang_graph_region_ptr_bits",
                                                  state->word, &state->pointer, &owner, 1);
      LLVMTypeRef types[] = {state->pointer, state->pointer, state->pointer};
      LLVMValueRef file = cod_llvm_text_bytes(state, cod_llvm_read_address(state, c));
      LLVMValueRef args[] = {owner, file, cod_llvm_dbmr_select(state, d, width)};
      cod_llvm_write_word(state, b, cod_llvm_word(state, 0));
      cod_llvm_write_word(state, a, cod_llvm_runtime_call(state, "cod_lang_dbmr_publish", state->word, types, args, 3));
      return true;
    }
    case COD_LLVM_BUILDER_CREATE: {
      if (a >= slots || b >= slots || (c == 0) != (d == 0)) return false;
      LLVMValueRef left = LLVMConstNull(state->pointer), right = LLVMConstNull(state->pointer);
      if (c) {
        if (c < 2 || d < 2 || c / 2 - 1 >= slots || d / 2 - 1 >= slots) return false;
        left = cod_llvm_read_address(state, c / 2 - 1);
        right = cod_llvm_read_address(state, d / 2 - 1);
      }
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef integer = LLVMInt32TypeInContext(state->session->context);
      LLVMTypeRef types[] = {state->pointer, state->pointer, state->pointer, integer};
      LLVMValueRef args[] = {
        cod_llvm_read_address(state, b), left, right, LLVMConstInt(integer, (c & 1) | ((d & 1) << 1), 0)
      };
      LLVMValueRef target = cod_llvm_runtime_call(state, "cod_lang_lexical_builder_create", state->pointer, types, args, 4);
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, target, state->word, ""));
      return true;
    }
    case COD_LLVM_BUILDER_APPEND: {
      if (a >= slots || b >= slots || c >= slots || d > 1) return false;
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef integer = LLVMInt32TypeInContext(state->session->context);
      LLVMTypeRef types[] = {state->pointer, state->pointer};
      LLVMValueRef args[] = {cod_llvm_read_address(state, b), cod_llvm_read_address(state, c)};
      const char *name = d ? "cod_lang_builder_append_builder" : "cod_lang_builder_append_text";
      LLVMValueRef status = cod_llvm_runtime_call(state, name, integer, types, args, 2);
      cod_llvm_write_word(state, a, LLVMBuildZExt(builder, status, state->word, ""));
      return true;
    }
    case COD_LLVM_DECODE_UTF8_SPAN:
    case COD_LLVM_BUILDER_APPEND_UTF8_SPAN: {
      if (a >= slots || b >= slots || c >= slots || d >= slots) return false;
      LLVMValueRef array = cod_llvm_read_address(state, c);
      LLVMValueRef bounds = cod_llvm_read_address(state, d);
      LLVMValueRef one = cod_llvm_word(state, 1);
      LLVMValueRef past = LLVMBuildGEP2(builder, state->word, bounds, &one, 1, "");
      LLVMValueRef data = cod_llvm_array_data(state, array);
      LLVMValueRef size = LLVMBuildLoad2(builder, state->word, array, "");
      LLVMValueRef lower = LLVMBuildLoad2(builder, state->word, bounds, "");
      LLVMValueRef upper = LLVMBuildLoad2(builder, state->word, past, "");
      if (command.opcode == COD_LLVM_DECODE_UTF8_SPAN) {
        LLVMTypeRef types[] = {state->pointer, state->word, state->word, state->pointer, state->word};
        LLVMValueRef args[] = {cod_llvm_read_address(state, b), lower, upper, data, size};
        LLVMValueRef width = cod_llvm_runtime_call(state, "cod_lang_decode_utf8_span", state->word, types, args, 5);
        cod_llvm_write_word(state, a, width);
        return true;
      }
      cod_llvm_supply_exception_site(state);
      LLVMTypeRef integer = LLVMInt32TypeInContext(state->session->context);
      LLVMTypeRef types[] = {state->pointer, state->pointer, state->word, state->word, state->word};
      LLVMValueRef args[] = {cod_llvm_read_address(state, b), data, size, lower, upper};
      LLVMValueRef status = cod_llvm_runtime_call(state, "cod_lang_builder_append_utf8_span", integer, types, args, 5);
      cod_llvm_write_word(state, a, LLVMBuildZExt(builder, status, state->word, ""));
      return true;
    }
    case COD_LLVM_TEXT_RELEASE: {
      if (a >= slots) return false;
      cod_llvm_supply_exception_site(state);
      LLVMValueRef allocations = LLVMBuildLoad2(builder, state->pointer, cod_llvm_slot(state, a), "");
      cod_llvm_runtime_call(state, "cod_lang_lexical_allocations_release",
                            LLVMVoidTypeInContext(state->session->context), &state->pointer, &allocations, 1);
      return true;
    }
    case COD_LLVM_BORROW_WORD_SLOT:
      if (a >= slots || b >= slots || a == b || state->slots[a] || current != state->entry) return false;
      state->slots[a] = cod_llvm_read_address(state, b);
      return true;
    case COD_LLVM_COPY:
    case COD_LLVM_ADDRESS:
    case COD_LLVM_LOAD_TARGET:
    case COD_LLVM_STORE_TARGET:
      if (a >= slots || b >= slots) return false;
      if (command.opcode == COD_LLVM_COPY) cod_llvm_write_word(state, a, cod_llvm_read_word(state, b));
      else if (command.opcode == COD_LLVM_ADDRESS)
        cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, cod_llvm_slot(state, b), state->word, ""));
      else if (command.opcode == COD_LLVM_LOAD_TARGET)
        cod_llvm_write_word(state, a, LLVMBuildLoad2(builder, state->word, cod_llvm_read_address(state, b), ""));
      else {
        LLVMValueRef target = cod_llvm_read_address(state, a);
        LLVMBuildStore(builder, cod_llvm_read_word(state, b), target);
      }
      return true;
    case COD_LLVM_COMPARE: {
      const LLVMIntPredicate predicates[] = {
        LLVMIntEQ, LLVMIntNE, LLVMIntULT, LLVMIntULE, LLVMIntUGT, LLVMIntUGE, LLVMIntSLT, LLVMIntSLE
      };
      if (a >= slots || b >= slots || c >= slots || d >= sizeof(predicates) / sizeof(predicates[0])) return false;
      LLVMValueRef comparison = LLVMBuildICmp(builder, predicates[d], cod_llvm_read_word(state, b),
          cod_llvm_read_word(state, c), "");
      cod_llvm_write_word(state, a, LLVMBuildZExt(builder, comparison, state->word, ""));
      return true;
    }
    case COD_LLVM_WRAP_ADD:
    case COD_LLVM_WRAP_SUBTRACT:
    case COD_LLVM_WORD_AND: {
      if (a >= slots || b >= slots || c >= slots || d) return false;
      LLVMValueRef left = cod_llvm_read_word(state, b), right = cod_llvm_read_word(state, c);
      LLVMValueRef value = command.opcode == COD_LLVM_WRAP_ADD ? LLVMBuildAdd(builder, left, right, "")
          : command.opcode == COD_LLVM_WRAP_SUBTRACT ? LLVMBuildSub(builder, left, right, "")
          : LLVMBuildAnd(builder, left, right, "");
      cod_llvm_write_word(state, a, value);
      return true;
    }
    case COD_LLVM_ADD:
    case COD_LLVM_MULTIPLY:
    case COD_LLVM_SUBTRACT:
    case COD_LLVM_DIVIDE:
    case COD_LLVM_REMAINDER:
    case COD_LLVM_BYTE_ADD:
    case COD_LLVM_BYTE_SUBTRACT:
    case COD_LLVM_BYTE_MULTIPLY:
    case COD_LLVM_BYTE_DIVIDE:
    case COD_LLVM_BYTE_REMAINDER:
    case COD_LLVM_U32_ADD:
    case COD_LLVM_U32_SUBTRACT:
    case COD_LLVM_U32_MULTIPLY:
    case COD_LLVM_U32_DIVIDE:
    case COD_LLVM_U32_REMAINDER:
    case COD_LLVM_I64_ADD:
    case COD_LLVM_I64_SUBTRACT:
    case COD_LLVM_I64_MULTIPLY:
    case COD_LLVM_I64_DIVIDE:
    case COD_LLVM_I64_REMAINDER:
      return cod_llvm_checked_arithmetic(state, command);
    case COD_LLVM_F32_ARITHMETIC:
    case COD_LLVM_F64_ARITHMETIC:
      return cod_llvm_float_arithmetic(state, command);
    case COD_LLVM_CONVERT_FLOAT:
      return cod_llvm_convert_float(state, command);
    case COD_LLVM_F32_INTEGER:
    case COD_LLVM_F64_INTEGER:
      return cod_llvm_float_integer(state, command);
    case COD_LLVM_F32_COMPARE:
    case COD_LLVM_F64_COMPARE:
      return cod_llvm_float_compare(state, command);
    case COD_LLVM_PARAMETER:
      if (a >= slots || state->current == state->program ||
          b >= LLVMCountParams(state->current) - state->transfers) return false;
      cod_llvm_write_word(state, a, LLVMGetParam(state->current, (unsigned)b + state->transfers));
      return true;
    case COD_LLVM_ARGUMENT:
      if (a >= slots || state->argument_count == state->argument_capacity) return false;
      state->arguments[state->argument_count++] = cod_llvm_read_word(state, a);
      return true;
    case COD_LLVM_HERE_ENTRY: {
      if (a >= slots || b >= state->function_count || c || d) return false;
      const cod_llvm_function *function = &state->functions[b];
      if (!function->here_entry || function->unit != state->unit_index) return false;
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, function->value, state->word, ""));
      return true;
    }
    case COD_LLVM_FUNCTION_VALUE_ENTRY: {
      if (a >= slots || b >= state->function_count || c > 1 || d) return false;
      const cod_llvm_function *function = &state->functions[b];
      if (!function->value || function->here_entry || (c == 0 && function->unit != state->unit_index) ||
          !cod_llvm_internal_entry(state, function->value, c))
        return false;
      cod_llvm_write_word(state, a, LLVMBuildPtrToInt(builder, function->value, state->word, ""));
      return true;
    }
    case COD_LLVM_ACTION_TAG: {
      if (a >= slots || b >= state->function_count || c > 1 || d || !state->functions[b].action_tag) return false;
      const cod_llvm_function *selection = &state->functions[b];
      cod_llvm_write_word(state, a, cod_llvm_word(state, c ? selection->action_ordinal : selection->action_tag));
      return true;
    }
    case COD_LLVM_TRANSFER:
    case COD_LLVM_TRANSFER_HERE:
    case COD_LLVM_INVOKE:
    case COD_LLVM_INVOKE_HERE:
    case COD_LLVM_INVOKE_FUNCTION_VALUE:
    case COD_LLVM_INVOKE_ACTION:
      return cod_llvm_invoke_words(state, command);
    case COD_LLVM_NATIVE_ARGUMENT:
      return cod_llvm_native_argument(state, command);
    case COD_LLVM_NATIVE_CALL:
    case COD_LLVM_NATIVE_CONSTRUCT:
      return cod_llvm_invoke_native(state, command, index);
    case COD_LLVM_NATIVE_HERE_CALL:
      return cod_llvm_invoke_native_here(state, command);
    case COD_LLVM_NATIVE_DESTROY: {
      if (b >= slots || c || d) return false;
      LLVMContextRef context = state->session->context;
      LLVMValueRef destroy = cod_llvm_native_adapter(state, a, "_destroy",
          LLVMVoidTypeInContext(context), &state->word, 1);
      if (!destroy) return false;
      LLVMValueRef resource = cod_llvm_read_word(state, b);
      LLVMBuildCall2(builder, LLVMGlobalGetValueType(destroy), destroy, &resource, 1, "");
      return true;
    }
    case COD_LLVM_NATIVE_FAILURE_PAYLOAD: {
      if (a >= slots || b >= slots || c == 0 || c > PTRDIFF_MAX - 24 || d) return false;
      LLVMValueRef prefix = cod_llvm_word(state, 3);
      LLVMValueRef destination = LLVMBuildGEP2(builder, state->word,
          cod_llvm_read_address(state, a), &prefix, 1, "");
      LLVMBuildMemCpy(builder, destination, 1, cod_llvm_read_address(state, b), 1, cod_llvm_word(state, c));
      return true;
    }
    case COD_LLVM_PRINT:
      if (a >= slots) return false;
      cod_llvm_print_word(state, a);
      return true;
    case COD_LLVM_BOUNDS_COMPACT:
    case COD_LLVM_BOUNDS_RANGE:
    case COD_LLVM_BOUNDS_COPY:
    case COD_LLVM_BOUNDS_STORE:
    case COD_LLVM_BOUNDS_LOAD:
      return cod_llvm_bounds_command(state, command);
    case COD_LLVM_RETURN: {
      if (a >= slots || b >= slots || c >= slots || d >= slots || state->current == state->program)
        return false;
      LLVMValueRef value = LLVMGetUndef(state->result);
      value = LLVMBuildInsertValue(builder, value, cod_llvm_read_word(state, a), 0, "");
      value = LLVMBuildInsertValue(builder, value, cod_llvm_read_word(state, b), 1, "");
      value = LLVMBuildInsertValue(builder, value, cod_llvm_read_word(state, c), 2, "");
      value = LLVMBuildInsertValue(builder, value, d ? cod_llvm_read_word(state, d) : cod_llvm_word(state, 0), 3, "");
      if (state->owned_outcomes)
        value = LLVMBuildInsertValue(builder, value,
            cod_llvm_read_address(state, COD_LLVM_PENDING_EXCEPTION_OWNER), 4, "");
      if (state->actor_outcomes) {
        LLVMValueRef pending = LLVMBuildLoad2(builder, state->word, state->actor_pending, "");
        LLVMValueRef reason = LLVMBuildIsNotNull(builder, pending, "");
        value = LLVMBuildInsertValue(builder, value, reason, cod_llvm_actor_field(state), "");
      }
      if (state->bounds_words) {
        LLVMValueRef category = cod_llvm_read_word(state, b);
        LLVMValueRef is_bounds = cod_llvm_is_bounds(state, category);
        for (unsigned word = 0; word < state->bounds_words; ++word) {
          LLVMValueRef payload = LLVMBuildSelect(builder, is_bounds,
              cod_llvm_bounds_word(state, COD_LLVM_PENDING_BOUNDS, word), cod_llvm_word(state, 0), "");
          value = LLVMBuildInsertValue(builder, value, payload, cod_llvm_bounds_field(state) + word, "");
        }
      }
      if (state->transfers) {
        LLVMBuildStore(builder, value, LLVMGetParam(state->current, 0));
        LLVMBuildRetVoid(builder);
      } else {
        LLVMBuildRet(builder, value);
      }
      return true;
    }
    case COD_LLVM_FINISH:
      if (b >= slots || c >= slots || d > 1 || (d && a >= slots) ||
          LLVMGetReturnType(LLVMGlobalGetValueType(state->current)) != LLVMInt32TypeInContext(state->session->context)) return false;
      if (d) cod_llvm_finish_retained_program(state, a, b, c);
      else cod_llvm_finish_program(state, b, c);
      return true;
    default:
      return false;
  }
}

typedef struct cod_llvm_limits {
  size_t labels, slots, exception_names, dbmr_schemas, action_selections;
  unsigned arity;
  uint64_t site_limit;
  bool owned_outcomes, native_calls, native_entries, host_arguments, actor_outcomes, action_calls, transfers;
  unsigned host_paths, bounds_words;
} cod_llvm_limits;

static bool cod_llvm_needs_host_main(const cod_llvm_limits *limits) {
  return limits->host_arguments || limits->host_paths;
}

static bool cod_llvm_measure_units(const cod_llvm_command_unit *units, size_t count, cod_llvm_limits *limits) {
  *limits = (cod_llvm_limits){.arity = 1, .site_limit = count > 1 ? 1 : 0};
  for (size_t u = 0; u < count; ++u) {
    const cod_llvm_command_unit *unit = &units[u];
    if (!unit->records || !unit->count || unit->count > PTRDIFF_MAX / sizeof(cod_llvm_command) ||
        !unit->labels || unit->labels > PTRDIFF_MAX / sizeof(LLVMBasicBlockRef) ||
        !unit->slots || unit->slots > PTRDIFF_MAX / sizeof(LLVMValueRef) ||
        (unit->literal_count && !unit->literals)) return false;
    if (count > 1) {
      if (!unit->source_name || !*unit->source_name ||
          unit->source_size >= UINT64_MAX - limits->site_limit) return false;
      limits->site_limit += unit->source_size + UINT64_C(1);
    }
    if (unit->labels > limits->labels) limits->labels = unit->labels;
    if (unit->slots > limits->slots) limits->slots = unit->slots;
    unsigned arguments = 0;
    for (size_t i = 0; i < unit->count; ++i) {
      const cod_llvm_command command = cod_llvm_word_record(unit->records, i);
      if (command.opcode == COD_LLVM_DBMR_SCHEMA) {
        if (limits->dbmr_schemas >= PTRDIFF_MAX / sizeof(cod_llvm_dbmr_descriptors)) return false;
        ++limits->dbmr_schemas;
      }
      if (command.opcode == COD_LLVM_INVOKE_ACTION) limits->action_calls = true;
      if (command.opcode == COD_LLVM_HOST_ARGUMENTS) {
        if (command.a >= unit->slots || command.b || command.c || command.d) return false;
        limits->host_arguments = true;
      }
      if (command.opcode == COD_LLVM_HOST_PATH) {
        if (command.a >= unit->slots || !cod_llvm_host_path_selector(command.b) || command.c || command.d)
          return false;
        limits->host_paths |= (unsigned)command.b;
      }
      if (command.opcode == COD_LLVM_ACTOR_COMPLETION) limits->actor_outcomes = true;
      if (command.opcode == COD_LLVM_BOUNDS_RANGE) limits->bounds_words = COD_LLVM_MAX_BOUNDS_WORDS;
      if (command.opcode == COD_LLVM_BOUNDS_COMPACT && !limits->bounds_words)
        limits->bounds_words = COD_LLVM_COMPACT_BOUNDS_WORDS;
      if (command.opcode == COD_LLVM_NATIVE_ENTRY) {
        cod_llvm_entry_shape shape;
        if (arguments || !cod_llvm_entry_signature(unit, i, command, &shape)) return false;
        limits->native_entries = true;
        if (shape.arity > limits->arity) limits->arity = shape.arity;
        i += shape.inputs;
        continue;
      }
      if (command.opcode == COD_LLVM_NATIVE_ENTRY_PARAMETER) return false;
      if (command.opcode == COD_LLVM_NATIVE_ARGUMENT || command.opcode == COD_LLVM_ARGUMENT) {
        if (arguments == UINT_MAX) return false;
        ++arguments;
      } else {
        if (command.opcode == COD_LLVM_NATIVE_CALL || command.opcode == COD_LLVM_NATIVE_CONSTRUCT) {
          limits->native_calls = true;
          if (command.d) {
            if (arguments == UINT_MAX) return false;
            ++arguments;
          }
          if (arguments > limits->arity) limits->arity = arguments;
        } else if (command.opcode == COD_LLVM_NATIVE_HERE_CALL) {
          const uint64_t offers = (command.d & ~native_here_managed_flag) / 16;
          if (!arguments || arguments > UINT_MAX - native_here_tail ||
              !offers || offers >= UINT_MAX || offers > unit->count) return false;
          limits->native_calls = true;
          if (arguments + native_here_tail > limits->arity) limits->arity = arguments + native_here_tail;
          if (offers + 1 > limits->arity) limits->arity = (unsigned)offers + 1;
        } else if (command.opcode == COD_LLVM_INVOKE_ACTION || command.opcode == COD_LLVM_INVOKE ||
                   command.opcode == COD_LLVM_TRANSFER || command.opcode == COD_LLVM_TRANSFER_HERE ||
                   command.opcode == COD_LLVM_INVOKE_HERE || command.opcode == COD_LLVM_INVOKE_FUNCTION_VALUE) {
          if (command.opcode == COD_LLVM_TRANSFER || command.opcode == COD_LLVM_TRANSFER_HERE)
            limits->transfers = true;
          if (command.opcode == COD_LLVM_INVOKE_HERE || command.opcode == COD_LLVM_TRANSFER_HERE) {
            if (arguments == UINT_MAX) return false;
            ++arguments;
          }
          if (arguments > limits->arity) limits->arity = arguments;
        }
        arguments = 0;
      }
      if (command.opcode == COD_LLVM_EXCEPTION_ACQUIRE || command.opcode == COD_LLVM_EXCEPTION_ROOT ||
          command.opcode == COD_LLVM_EXCEPTION_STORAGE || command.opcode == COD_LLVM_DEFER_AGGREGATE)
        limits->owned_outcomes = true;
      if (command.opcode == COD_LLVM_EXCEPTION_NAME) {
        if (++limits->exception_names > PTRDIFF_MAX / sizeof(cod_llvm_exception_name)) return false;
      }
      if (command.opcode != COD_LLVM_DECLARE) continue;
      if (command.b > UINT_MAX || command.b > unit->count) return false;
      if (command.d > 2 && (command.d - 2 > unit->literal_count ||
          ++limits->action_selections > UINT_MAX ||
          limits->action_selections > PTRDIFF_MAX / sizeof(cod_llvm_action_selection))) return false;
      if (command.b > limits->arity) limits->arity = (unsigned)command.b;
    }
  }
  return true;
}

static bool cod_llvm_collect_exception_name(cod_llvm_construction *state, const cod_llvm_command_unit *unit,
    uint64_t site_base, cod_llvm_command command) {
  const bool bounds = command.a == COD_LLVM_EXCEPTION_index_out_of_bounds;
  const bool category_valid = bounds ? state->bounds_words >= COD_LLVM_COMPACT_BOUNDS_WORDS :
      state->owned_outcomes && command.a >= 256 && command.a < COD_LLVM_FIRST_FATAL_CATEGORY;
  if (!category_valid || !unit->source_name || !*unit->source_name ||
      command.b >= unit->source_size || command.c == 0 || command.c > unit->literal_count || command.d ||
      state->exception_name_count == state->exception_name_capacity) return false;
  const cod_llvm_literal_spelling name = unit->literals[command.c - 1];
  if (!name.bytes || !name.size || name.size >= UINT_MAX || memchr(name.bytes, 0, name.size)) return false;
  state->exception_names[state->exception_name_count++] = (cod_llvm_exception_name){
    .category = command.a, .site = site_base + command.b, .offset = command.b,
    .source = unit->source_name, .spelling = name
  };
  return true;
}

static int cod_llvm_compare_exception_names(const void *left, const void *right) {
  const cod_llvm_exception_name *a = left, *b = right;
  if (a->site != b->site) return a->site < b->site ? -1 : 1;
  if (a->category != b->category) return a->category < b->category ? -1 : 1;
  return 0;
}

static bool cod_llvm_finish_exception_names(cod_llvm_construction *state) {
  if (state->exception_name_count != state->exception_name_capacity) return false;
  if (state->exception_name_count < 2) return true;
  cod_llvm_exception_name *names = state->exception_names;
  qsort(names, state->exception_name_count, sizeof(*names), cod_llvm_compare_exception_names);
  size_t unique = 1;
  for (size_t i = 1; i < state->exception_name_count; ++i) {
    const cod_llvm_exception_name *previous = &names[unique - 1], *next = &names[i];
    if (cod_llvm_compare_exception_names(previous, next) != 0) {
      names[unique++] = *next;
    } else if (previous->spelling.size != next->spelling.size ||
               memcmp(previous->spelling.bytes, next->spelling.bytes, previous->spelling.size) != 0) return false;
  }
  state->exception_name_count = unique;
  return true;
}

static uint64_t cod_llvm_action_selection_tag(cod_llvm_literal_spelling meaning) {
  uint64_t hash = UINT64_C(14695981039346656037);
  const unsigned char version[] = "CoD action selection 2";
  for (size_t i = 0; i < sizeof(version); ++i)
    hash = (hash ^ version[i]) * UINT64_C(1099511628211);
  for (size_t i = 0; i < meaning.size; ++i)
    hash = (hash ^ meaning.bytes[i]) * UINT64_C(1099511628211);
  return hash | cod_llvm_stable_action_bit;
}

static bool cod_llvm_collect_action_selection(cod_llvm_construction *state, const cod_llvm_command_unit *unit,
                                             cod_llvm_command command) {
  const uint64_t literal = command.d - 2;
  if (literal > unit->literal_count || state->action_selection_count == state->action_selection_capacity) return false;
  const cod_llvm_literal_spelling meaning = unit->literals[literal - 1];
  if (!meaning.bytes || !meaning.size) return false;
  state->action_selections[state->action_selection_count++] = (cod_llvm_action_selection){
    .tag = cod_llvm_action_selection_tag(meaning), .entry = (size_t)command.a, .meaning = meaning
  };
  return true;
}

static int cod_llvm_compare_action_tags(const void *left, const void *right) {
  const uint64_t a = ((const cod_llvm_action_selection *)left)->tag;
  const uint64_t b = ((const cod_llvm_action_selection *)right)->tag;
  return (a > b) - (a < b);
}

static bool cod_llvm_finish_action_selections(cod_llvm_construction *state) {
  const size_t count = state->action_selection_count;
  if (count != state->action_selection_capacity) return false;
  if (!count) return true;
  cod_llvm_action_selection *choices = state->action_selections;
  qsort(choices, count, sizeof(*choices), cod_llvm_compare_action_tags);
  size_t unique = 0;
  for (size_t i = 0; i < count; ++i) {
    const cod_llvm_action_selection choice = choices[i];
    cod_llvm_function *function = &state->functions[choice.entry];
    if (!function->action_tag || function->action_tag >= cod_llvm_stable_action_bit) return false;
    function->action_tag = choice.tag;
    if (unique && choices[unique - 1].tag == choice.tag) {
      const cod_llvm_action_selection *previous = &choices[unique - 1];
      if (previous->meaning.size != choice.meaning.size ||
          memcmp(previous->meaning.bytes, choice.meaning.bytes, choice.meaning.size) ||
          LLVMGlobalGetValueType(state->functions[previous->entry].value) != LLVMGlobalGetValueType(function->value))
        return false;
    } else {
      choices[unique++] = choice;
    }
  }
  state->action_selection_count = unique;
  return true;
}

static void cod_llvm_emit_action_lookup(cod_llvm_construction *state, uint32_t local_count) {
  LLVMContextRef context = state->session->context;
  LLVMValueRef lookup = LLVMAddFunction(state->session->module, "cod.action.selection",
      LLVMFunctionType(state->pointer, &state->word, 1, false));
  LLVMSetLinkage(lookup, LLVMInternalLinkage);
  state->action_lookup = lookup;
  LLVMBuilderRef builder = state->session->builder;
  LLVMBasicBlockRef entry = LLVMAppendBasicBlockInContext(context, lookup, "entry");
  LLVMBasicBlockRef fallback = LLVMAppendBasicBlockInContext(context, lookup, "local");
  LLVMBasicBlockRef unknown = LLVMAppendBasicBlockInContext(context, lookup, "unknown");
  LLVMValueRef tag = LLVMGetParam(lookup, 0);
  LLVMPositionBuilderAtEnd(builder, entry);
  LLVMValueRef dispatch = LLVMBuildSwitch(builder, tag, fallback, (unsigned)state->action_selection_count);
  for (size_t i = 0; i < state->action_selection_count; ++i) {
    const cod_llvm_action_selection *choice = &state->action_selections[i];
    LLVMBasicBlockRef selected = LLVMAppendBasicBlockInContext(context, lookup, "selected");
    LLVMAddCase(dispatch, cod_llvm_word(state, choice->tag), selected);
    LLVMPositionBuilderAtEnd(builder, selected);
    LLVMBuildRet(builder, state->functions[choice->entry].value);
  }
  LLVMPositionBuilderAtEnd(builder, fallback);
  LLVMBasicBlockRef local = LLVMAppendBasicBlockInContext(context, lookup, "local.entry");
  LLVMBuildCondBr(builder, LLVMBuildICmp(builder, LLVMIntULE, tag, cod_llvm_word(state, local_count), ""),
                  local, unknown);
  LLVMPositionBuilderAtEnd(builder, local);
  LLVMValueRef indices[] = {cod_llvm_word(state, 0), tag};
  LLVMValueRef cell = LLVMBuildGEP2(builder, state->action_table_type, state->action_table, indices, 2, "");
  LLVMBuildRet(builder, LLVMBuildLoad2(builder, state->pointer, cell, ""));
  LLVMPositionBuilderAtEnd(builder, unknown);
  LLVMBuildRet(builder, LLVMConstNull(state->pointer));
  LLVMClearInsertionPosition(builder);
}

static bool cod_llvm_declare_functions(cod_llvm_construction *state, const cod_llvm_limits *limits) {
  cod_llvm_session *session = state->session;
  bool entry_declared = false;
  uint32_t actions = 0;
  uint64_t site_base = state->site_base;
  for (size_t u = 0; u < state->unit_count; ++u) {
    const cod_llvm_command_unit *unit = &state->units[u];
    for (size_t i = 0; i < unit->count; ++i) {
      const cod_llvm_command command = cod_llvm_word_record(unit->records, i);
      if (command.opcode == COD_LLVM_EXCEPTION_NAME &&
          !cod_llvm_collect_exception_name(state, unit, site_base, command)) return false;
      if (command.opcode != COD_LLVM_DECLARE) continue;
      if (command.a >= state->function_count || state->functions[command.a].value || command.c > 1)
        return false;
      const bool entry = command.c != 0;
      const bool here_entry = command.d == 1;
      const bool action_entry = command.d >= 2;
      if (entry && (entry_declared || command.b != 0 || command.d)) return false;
      if (here_entry && command.b == 0) return false;
      if (action_entry && (command.b < 2 || actions == UINT32_MAX)) return false;
      if (command.d > 2 && !cod_llvm_collect_action_selection(state, unit, command)) return false;
      LLVMTypeRef signature = entry ? LLVMFunctionType(LLVMInt32TypeInContext(session->context), NULL, 0, false)
          : cod_llvm_internal_type(state, (unsigned)command.b);
      char name[32];
      snprintf(name, sizeof(name), "cod.proc.%" PRIu64, command.a);
      LLVMValueRef function = LLVMAddFunction(session->module,
          entry ? (cod_llvm_needs_host_main(limits) ? "cod.program" : "main") : name, signature);
      if (!entry || cod_llvm_needs_host_main(limits)) LLVMSetLinkage(function, LLVMInternalLinkage);
      if (entry) state->program = function;
      else if (state->transfers) LLVMSetFunctionCallConv(function, cod_llvm_tail_cc);
      const uint32_t action_ordinal = action_entry ? ++actions : 0;
      state->functions[command.a] = (cod_llvm_function){
          .value = function, .unit = u, .here_entry = here_entry,
          .action_tag = action_ordinal, .action_ordinal = action_ordinal};
      ++state->functions_to_begin;
      entry_declared = entry_declared || entry;
    }
    if (state->unit_count > 1) site_base += unit->source_size + UINT64_C(1);
  }
  if (!cod_llvm_finish_action_selections(state)) return false;
  /* A typed DBMR reader can contain a checked action invocation even when
     its executable offers no entries. The open validator refuses every tag. */
  if (actions || limits->action_calls) {
    const uint64_t count = (uint64_t)actions + 1;
    if (count > PTRDIFF_MAX / sizeof(LLVMValueRef)) return false;
    LLVMValueRef *entries = malloc((size_t)count * sizeof(*entries));
    if (!entries) return false;
    LLVMValueRef absent = LLVMConstNull(state->pointer);
    for (uint64_t ordinal = 0; ordinal < count; ++ordinal) entries[ordinal] = absent;
    for (size_t index = 0; index < state->function_count; ++index) {
      const cod_llvm_function *function = &state->functions[index];
      if (function->action_ordinal)
        entries[function->action_ordinal] = function->value;
    }
    state->action_table_type = LLVMArrayType2(state->pointer, count);
    state->action_table = LLVMAddGlobal(session->module, state->action_table_type, "cod.action.entries");
    LLVMSetLinkage(state->action_table, LLVMInternalLinkage);
    LLVMSetGlobalConstant(state->action_table, true);
    LLVMSetInitializer(state->action_table, LLVMConstArray2(state->pointer, entries, count));
    free(entries);
    if (!actions || state->action_selection_count) cod_llvm_emit_action_lookup(state, actions);
  }
  return (entry_declared || (limits->native_entries && !cod_llvm_needs_host_main(limits))) &&
      cod_llvm_finish_exception_names(state);
}

static void cod_llvm_prepare_host_paths(cod_llvm_construction *state, LLVMValueRef main, LLVMValueRef prepared,
    unsigned requested, bool has_arguments, LLVMBasicBlockRef ready, LLVMBasicBlockRef failed) {
  LLVMContextRef context = state->session->context;
  LLVMBuilderRef builder = state->session->builder;
  LLVMTypeRef i32 = LLVMInt32TypeInContext(context);
  LLVMBasicBlockRef image = LLVMAppendBasicBlockInContext(context, main, "executable.unavailable");
  LLVMBasicBlockRef cwd = LLVMAppendBasicBlockInContext(context, main, "launch.dir.unavailable");
  LLVMBasicBlockRef allocation = LLVMAppendBasicBlockInContext(context, main, "path.out.of.memory");
  LLVMBasicBlockRef cleanup = has_arguments ?
      LLVMAppendBasicBlockInContext(context, main, "path.failed") : failed;
  LLVMTypeRef types[] = {i32, state->pointer};
  LLVMValueRef inputs[] = {LLVMConstInt(i32, requested, false), prepared};
  LLVMValueRef status = cod_llvm_runtime_call(state, "cod_lang_host_paths_prepare", i32, types, inputs, 2);
  LLVMValueRef decision = LLVMBuildSwitch(builder, status, allocation, 3);
  LLVMAddCase(decision, LLVMConstInt(i32, COD_HOST_PATHS_READY, false), ready);
  LLVMAddCase(decision, LLVMConstInt(i32, COD_HOST_EXECUTABLE_UNAVAILABLE, false), image);
  LLVMAddCase(decision, LLVMConstInt(i32, COD_HOST_LAUNCH_DIR_UNAVAILABLE, false), cwd);

  LLVMPositionBuilderAtEnd(builder, image);
  cod_llvm_host_preparation_error(state->session, "could not determine the host executable path\n", NULL);
  LLVMBuildBr(builder, cleanup);
  LLVMPositionBuilderAtEnd(builder, cwd);
  cod_llvm_host_preparation_error(state->session, "could not determine the host launch directory\n", NULL);
  LLVMBuildBr(builder, cleanup);
  LLVMPositionBuilderAtEnd(builder, allocation);
  cod_llvm_host_preparation_error(state->session, "host path snapshot is out of memory\n", NULL);
  LLVMBuildBr(builder, cleanup);
  if (has_arguments) {
    LLVMPositionBuilderAtEnd(builder, cleanup);
    cod_llvm_release_host_owner(state->session, LLVMBuildLoad2(builder, state->pointer, prepared, "arguments"));
    LLVMBuildBr(builder, failed);
  }
}

static void cod_llvm_prepare_host_launch(cod_llvm_construction *state, LLVMValueRef main, LLVMValueRef prepared,
    LLVMValueRef descriptor, unsigned requested, bool has_owner, LLVMBasicBlockRef ready, LLVMBasicBlockRef failed) {
  LLVMContextRef context = state->session->context;
  LLVMBuilderRef builder = state->session->builder;
  LLVMTypeRef i32 = LLVMInt32TypeInContext(context);
  LLVMBasicBlockRef invalid = LLVMAppendBasicBlockInContext(context, main, "launch.invalid");
  LLVMBasicBlockRef allocation = LLVMAppendBasicBlockInContext(context, main, "launch.out.of.memory");
  LLVMBasicBlockRef cleanup = has_owner ? LLVMAppendBasicBlockInContext(context, main, "launch.failed") : failed;
  LLVMTypeRef types[] = {i32, i32, state->pointer};
  LLVMValueRef inputs[] = {descriptor, LLVMConstInt(i32, requested, false), prepared};
  LLVMValueRef status = cod_llvm_runtime_call(state, "cod_lang_host_launch_prepare", i32, types, inputs, 3);
  LLVMValueRef decision = LLVMBuildSwitch(builder, status, invalid, 2);
  LLVMAddCase(decision, LLVMConstInt(i32, COD_HOST_LAUNCH_READY, false), ready);
  LLVMAddCase(decision, LLVMConstInt(i32, COD_HOST_LAUNCH_OUT_OF_MEMORY, false), allocation);
  LLVMPositionBuilderAtEnd(builder, invalid);
  cod_llvm_host_preparation_error(state->session, "invalid host launch metadata\n", NULL);
  LLVMBuildBr(builder, cleanup);
  LLVMPositionBuilderAtEnd(builder, allocation);
  cod_llvm_host_preparation_error(state->session, "host launch metadata is out of memory\n", NULL);
  LLVMBuildBr(builder, cleanup);
  if (has_owner) {
    LLVMPositionBuilderAtEnd(builder, cleanup);
    cod_llvm_release_host_owner(state->session, LLVMBuildLoad2(builder, state->pointer, prepared, "host.owner"));
    LLVMBuildBr(builder, failed);
  }
}

static void cod_llvm_close_host_launch(cod_llvm_construction *state, LLVMTypeRef i32, LLVMValueRef descriptor) {
  if (descriptor)
    cod_llvm_runtime_call(state, "cod_lang_host_launch_close",
        LLVMVoidTypeInContext(state->session->context), &i32, &descriptor, 1);
}

/* The logical program already handles its shutdown and returns its status.
   Keep the host snapshot live across that call, including its final reports. */
static void cod_llvm_build_host_main(cod_llvm_construction *state, const cod_llvm_limits *limits) {
  cod_llvm_supply_exception_site(state);
  cod_llvm_session *session = state->session;
  LLVMContextRef context = session->context;
  LLVMBuilderRef builder = session->builder;
  LLVMTypeRef i32 = LLVMInt32TypeInContext(context), pointer = state->pointer;
  LLVMTypeRef parameters[] = {i32, pointer};
  LLVMValueRef main = LLVMAddFunction(session->module, "main", LLVMFunctionType(i32, parameters, 2, false));
  LLVMBasicBlockRef entry = LLVMAppendBasicBlockInContext(context, main, "entry");
  LLVMBasicBlockRef run = LLVMAppendBasicBlockInContext(context, main, "command");
  LLVMBasicBlockRef failed = LLVMAppendBasicBlockInContext(context, main, "failed");
  const unsigned physical = limits->host_paths & (COD_HOST_EXECUTABLE | COD_HOST_LAUNCH_DIR);
  const unsigned launch = limits->host_paths & COD_HOST_LAUNCH_METADATA;
  LLVMBasicBlockRef paths = physical && limits->host_arguments ?
      LLVMAppendBasicBlockInContext(context, main, "paths") : entry;
  LLVMBasicBlockRef metadata = launch && (limits->host_arguments || physical) ?
      LLVMAppendBasicBlockInContext(context, main, "launch") : entry;
  LLVMPositionBuilderAtEnd(builder, entry);
  LLVMValueRef descriptor = launch ?
      cod_llvm_runtime_call(state, "cod_lang_host_launch_claim", i32, NULL, NULL, 0) : NULL;
  LLVMValueRef prepared = LLVMBuildAlloca(builder, pointer, "prepared");
  if (!limits->host_arguments)
    LLVMBuildStore(builder, LLVMConstNull(pointer), prepared);
  if (limits->host_arguments)
    cod_llvm_prepare_host_arguments(state->session, main, prepared, physical ? paths : (launch ? metadata : run), failed);
  if (physical) {
    LLVMPositionBuilderAtEnd(builder, paths);
    cod_llvm_prepare_host_paths(state, main, prepared, physical, limits->host_arguments, launch ? metadata : run, failed);
  }
  if (launch) {
    LLVMPositionBuilderAtEnd(builder, metadata);
    cod_llvm_prepare_host_launch(state, main, prepared, descriptor, launch, limits->host_arguments || physical, run, failed);
  }
  LLVMPositionBuilderAtEnd(builder, run);
  cod_llvm_close_host_launch(state, i32, descriptor);
  LLVMValueRef owner = LLVMBuildLoad2(builder, pointer, prepared, "owner");
  LLVMBuildStore(builder, owner, state->host_arguments);
  LLVMValueRef status = LLVMBuildCall2(builder, LLVMGlobalGetValueType(state->program),
      state->program, NULL, 0, "");
  LLVMBuildStore(builder, LLVMConstNull(pointer), state->host_arguments);
  cod_llvm_release_host_owner(state->session, owner);
  LLVMBuildRet(builder, status);

  LLVMPositionBuilderAtEnd(builder, failed);
  cod_llvm_close_host_launch(state, i32, descriptor);
  LLVMBuildRet(builder, LLVMConstInt(i32, 70, false));
}

static bool cod_llvm_build_entries(cod_llvm_construction *state) {
  cod_llvm_supply_exception_site(state);
  LLVMContextRef context = state->session->context;
  LLVMTypeRef type = LLVMInt1TypeInContext(context);
  state->entry_active = LLVMAddGlobal(state->session->module, type, "cod.entry.active");
  LLVMSetInitializer(state->entry_active, LLVMConstNull(type));
  LLVMSetLinkage(state->entry_active, LLVMInternalLinkage);
  LLVMSetThreadLocalMode(state->entry_active, LLVMGeneralDynamicTLSModel);
  for (state->unit_index = 0; state->unit_index < state->unit_count; ++state->unit_index) {
    const cod_llvm_command_unit *unit = &state->units[state->unit_index];
    for (size_t i = 0; i < unit->count; ++i) {
      const cod_llvm_command command = cod_llvm_word_record(unit->records, i);
      if (command.opcode != COD_LLVM_NATIVE_ENTRY) continue;
      cod_llvm_entry_shape shape;
      if (!cod_llvm_entry_signature(unit, i, command, &shape) ||
          !cod_llvm_build_entry(state, i, command, shape)) return false;
      i += shape.inputs;
    }
  }
  return true;
}

static bool cod_llvm_build_unit(cod_llvm_construction *state) {
  const cod_llvm_command_unit *unit = &state->units[state->unit_index];
  cod_llvm_session *session = state->session;
  state->current = NULL;
  state->entry = NULL;
  LLVMClearInsertionPosition(session->builder);
  memset(state->blocks, 0, unit->labels * sizeof(*state->blocks));
  for (size_t i = 0; i < unit->count; ++i) {
    const cod_llvm_command command = cod_llvm_word_record(unit->records, i);
    if (command.opcode != COD_LLVM_POSITION) continue;
    if (command.a >= unit->labels || command.b >= state->function_count || state->blocks[command.a])
      return false;
    const cod_llvm_function *function = &state->functions[command.b];
    if (!function->value || function->unit != state->unit_index) return false;
    state->blocks[command.a] = LLVMAppendBasicBlockInContext(session->context, function->value, "");
  }
  for (size_t i = 0; i < unit->count; ++i) {
    const cod_llvm_command command = cod_llvm_word_record(unit->records, i);
    if (command.opcode == COD_LLVM_DBMR_SCHEMA) {
      if (!cod_llvm_dbmr_schema_records(state, unit, i + 1, command)) return false;
      i += (size_t)command.c;
    } else if (command.opcode == COD_LLVM_ARRAY_LITERAL) {
      if (!cod_llvm_array_literal(state, unit, i + 1, command)) return false;
      i += (size_t)(command.d / 4);
    } else if (!cod_llvm_construct_command(state, command, i)) return false;
  }
  return state->argument_count == 0;
}

bool cod_llvm_construct_units(cod_llvm_session *session, const cod_llvm_command_unit *units,
    size_t unit_count, size_t function_count) {
  if (!session || !session->builder || !session->context || !session->module ||
      LLVMGetFirstFunction(session->module) || !units || !unit_count ||
      unit_count > PTRDIFF_MAX / sizeof(*units) || !function_count ||
      function_count > PTRDIFF_MAX / sizeof(cod_llvm_function)) return false;
  cod_llvm_limits limits;
  if (!cod_llvm_measure_units(units, unit_count, &limits) ||
      (limits.transfers && limits.arity == UINT_MAX)) return false;
  if (limits.owned_outcomes)
    for (size_t u = 0; u < unit_count; ++u)
      if (units[u].slots <= COD_LLVM_CALL_EXCEPTION_OWNER) return false;
  if (limits.bounds_words)
    for (size_t u = 0; u < unit_count; ++u)
      if (units[u].slots < COD_LLVM_CALL_BOUNDS + limits.bounds_words) return false;
  cod_llvm_construction state = {
    .session = session, .word = LLVMInt64TypeInContext(session->context), .host_argv = limits.host_arguments,
    .pointer = LLVMPointerTypeInContext(session->context, 0), .argument_capacity = limits.arity,
    .units = units, .unit_count = unit_count, .function_count = function_count,
    .site_base = unit_count > 1 ? 1 : 0, .site_limit = limits.site_limit, .owned_outcomes = limits.owned_outcomes,
    .exception_name_capacity = limits.exception_names, .dbmr_schema_capacity = limits.dbmr_schemas,
    .action_selection_capacity = limits.action_selections,
    .actor_outcomes = limits.actor_outcomes, .bounds_words = limits.bounds_words, .transfers = limits.transfers
  };
  LLVMTypeRef outcome_fields[6 + COD_LLVM_MAX_BOUNDS_WORDS] =
      {state.word, state.word, state.word, state.word, state.pointer};
  unsigned outcome_count = cod_llvm_actor_field(&state);
  if (state.actor_outcomes) outcome_fields[outcome_count++] = LLVMInt1TypeInContext(session->context);
  for (unsigned word = 0; word < state.bounds_words; ++word) outcome_fields[outcome_count++] = state.word;
  state.result = LLVMStructTypeInContext(session->context, outcome_fields, outcome_count, false);
  state.functions = calloc(function_count, sizeof(*state.functions));
  state.blocks = calloc(limits.labels, sizeof(*state.blocks));
  state.slots = calloc(limits.slots, sizeof(*state.slots));
  state.arguments = calloc(limits.arity + state.transfers, sizeof(*state.arguments));
  state.word_parameters = calloc(limits.arity + state.transfers, sizeof(*state.word_parameters));
  bool success = false;
  if (!state.functions || !state.blocks || !state.slots || !state.arguments || !state.word_parameters) goto done;
  if (limits.native_calls || limits.native_entries) {
    state.native_parameters = calloc(limits.arity, sizeof(*state.native_parameters));
    if (!state.native_parameters) goto done;
  }
  if (limits.exception_names) {
    state.exception_names = malloc(limits.exception_names * sizeof(*state.exception_names));
    if (!state.exception_names) goto done;
  }
  if (limits.action_selections) {
    state.action_selections = malloc(limits.action_selections * sizeof(*state.action_selections));
    if (!state.action_selections) goto done;
  }
  if (limits.dbmr_schemas) {
    state.dbmr_schemas = malloc(limits.dbmr_schemas * sizeof(*state.dbmr_schemas));
    if (!state.dbmr_schemas) goto done;
  }
  if (state.transfers) state.word_parameters[0] = state.pointer;
  for (unsigned i = 0; i < limits.arity; ++i) state.word_parameters[i + state.transfers] = state.word;
  if (!cod_llvm_declare_functions(&state, &limits)) goto done;
  if (limits.actor_outcomes && !state.program) goto done;
  if (cod_llvm_needs_host_main(&limits)) {
    state.host_arguments = LLVMAddGlobal(session->module, state.pointer, "cod.host.arguments");
    LLVMSetLinkage(state.host_arguments, LLVMInternalLinkage);
    LLVMSetInitializer(state.host_arguments, LLVMConstNull(state.pointer));
  }
  if (limits.native_entries && !cod_llvm_build_entries(&state)) goto done;
  for (state.unit_index = 0; state.unit_index < unit_count; ++state.unit_index) {
    if (!cod_llvm_build_unit(&state)) goto done;
    if (unit_count > 1) state.site_base += units[state.unit_index].source_size + UINT64_C(1);
  }
  if (state.functions_to_begin != 0) goto done;
  if (cod_llvm_needs_host_main(&limits)) cod_llvm_build_host_main(&state, &limits);
  success = true;

done:
  free(state.action_selections);
  free(state.dbmr_schemas);
  free(state.native_parameters);
  free(state.exception_names);
  free(state.word_parameters);
  free(state.arguments);
  free(state.slots);
  free(state.blocks);
  free(state.functions);
  return success;
}

bool cod_llvm_construct_source_records(cod_llvm_session *session, const void *records,
    size_t count, size_t labels, size_t slots, const uint8_t *source, size_t source_size) {
  const cod_llvm_command_unit unit = {
    .records = records, .count = count, .labels = labels, .slots = slots, .source = source, .source_size = source_size
  };
  return cod_llvm_construct_units(session, &unit, 1, labels);
}

bool cod_llvm_construct_word_records(cod_llvm_session *session, const void *records,
    size_t count, size_t labels, size_t slots) {
  return cod_llvm_construct_source_records(session, records, count, labels, slots, NULL, 0);
}

bool cod_llvm_construct_words(cod_llvm_session *session, const cod_llvm_command *commands,
    size_t count, size_t labels, size_t slots) {
  return cod_llvm_construct_word_records(session, commands, count, labels, slots);
}
