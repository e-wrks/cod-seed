/*===--- lang_dbmr_llvm_c.h - LLVM emission for prepared DBMR shapes -----===*/
#ifndef COD_LANG_DBMR_LLVM_C_H
#define COD_LANG_DBMR_LLVM_C_H

#include "cod_sha256.h"
#include "lang_llvm_c.h"
#include "runtime/cod_lang_runtime.h"

#include <stdlib.h>
#include <string.h>

typedef struct cod_llvm_dbmr_text {
  const char *bytes;
  size_t length;
} cod_llvm_dbmr_text;

typedef struct cod_llvm_dbmr_field {
  cod_llvm_dbmr_text name;
  uint64_t offset;
  size_t target;
  char storage, access, binding;
} cod_llvm_dbmr_field;

typedef struct cod_llvm_dbmr_member {
  cod_llvm_dbmr_text name, canonical;
  uint64_t code;
} cod_llvm_dbmr_member;

typedef struct cod_llvm_dbmr_action_choice {
  uint64_t tag;
  size_t receiver;
} cod_llvm_dbmr_action_choice;

/* Both compilers supply completed geometry and defining names. Array indices
   are root-local ordinals assigned by discovery in declaration field order. */
typedef struct cod_llvm_dbmr_shape {
  char kind; /* R root, P product, E enum, S scalar, N numeric brand, O opaque brand, A array, D/U action. */
  bool backed;
  uint64_t bytes, alignment;
  cod_llvm_dbmr_text module, name, backing;
  const cod_llvm_dbmr_field *fields;
  const cod_llvm_dbmr_member *members; /* Ordered by spelling. */
  const cod_llvm_dbmr_action_choice *actions; /* Ordered by tag. */
  size_t count;
  size_t axis, element; /* A: index and element. U: input and result. D: result in element. */
} cod_llvm_dbmr_shape;

typedef struct cod_llvm_dbmr_encoding {
  char *bytes;
  size_t size, capacity;
  bool failed;
} cod_llvm_dbmr_encoding;

static inline void cod_llvm_dbmr_append(cod_llvm_dbmr_encoding *out, const void *bytes, size_t length) {
  if (!length || out->failed) return;
  if (!bytes || length > PTRDIFF_MAX - out->size) {
    out->failed = true;
    return;
  }
  const size_t need = out->size + length;
  if (need > out->capacity) {
    size_t capacity = out->capacity > PTRDIFF_MAX / 2 ? PTRDIFF_MAX : out->capacity * 2;
    if (capacity < need) capacity = need;
    char *storage = (char *)realloc(out->bytes, capacity);
    if (!storage) {
      out->failed = true;
      return;
    }
    out->bytes = storage;
    out->capacity = capacity;
  }
  memcpy(out->bytes + out->size, bytes, length);
  out->size = need;
}

static inline void cod_llvm_dbmr_word(cod_llvm_dbmr_encoding *out, uint64_t value) {
  unsigned char bytes[8];
  for (unsigned i = 0; i < 8; ++i) bytes[i] = (unsigned char)(value >> (8 * i));
  cod_llvm_dbmr_append(out, bytes, sizeof(bytes));
}

static inline void cod_llvm_dbmr_string(cod_llvm_dbmr_encoding *out, cod_llvm_dbmr_text text) {
  cod_llvm_dbmr_word(out, text.length);
  cod_llvm_dbmr_append(out, text.bytes, text.length);
}

static inline bool cod_llvm_dbmr_record(char kind) { return kind == 'P' || kind == 'R'; }
static inline bool cod_llvm_dbmr_brand(char kind) { return kind == 'N' || kind == 'O'; }
static inline bool cod_llvm_dbmr_action(char kind) { return kind == 'D' || kind == 'U'; }

static inline bool cod_llvm_dbmr_scalar_is(const cod_llvm_dbmr_shape *shape, const char *name, size_t length) {
  return shape->kind == 'S' && shape->name.length == length && !memcmp(shape->name.bytes, name, length);
}

/* A size is the exclusive stop, so the count itself must fit the axis. */
static inline uint64_t cod_llvm_dbmr_axis_limit(const cod_llvm_dbmr_shape *axis) {
  if (axis->kind != 'S' && axis->kind != 'N') return 0;
  const cod_llvm_dbmr_text type = axis->kind == 'S' ? axis->name : axis->backing;
  if (type.length == 5 && !memcmp(type.bytes, "UInt8", 5)) return UINT8_MAX;
  if (type.length == 6 && !memcmp(type.bytes, "UInt32", 6)) return UINT32_MAX;
  if (type.length == 6 && !memcmp(type.bytes, "UInt64", 6)) return UINT64_MAX;
  return 0;
}

static inline bool cod_llvm_dbmr_valid_shapes(const cod_llvm_dbmr_shape *shapes, size_t count,
                                                size_t identity_count, uint64_t width, bool action_profile) {
  if (shapes[0].kind != 'R' || !shapes[0].backed) return false;
  for (size_t i = 0; i < count; ++i) {
    const cod_llvm_dbmr_shape *shape = &shapes[i];
    const size_t target_limit = i < identity_count ? identity_count : count;
    if (shape->bytes > PTRDIFF_MAX || !shape->alignment ||
        (shape->alignment & (shape->alignment - 1)) || shape->bytes % shape->alignment) return false;
    if (cod_llvm_dbmr_record(shape->kind)) {
      if (shape->count && !shape->fields) return false;
      for (size_t j = 0; j < shape->count; ++j) {
        const cod_llvm_dbmr_field *field = &shape->fields[j];
        if (field->target >= target_limit || field->offset > shape->bytes) return false;
        if (cod_llvm_dbmr_action(shapes[field->target].kind) && field->storage != 'V') return false;
        if (field->storage != 'V' && field->storage != 'R' && field->storage != 'P') return false;
        if (field->storage != 'V' && !shape->backed) return false;
        if (field->storage == 'V' && shapes[field->target].kind == 'A') return false;
        const uint64_t bytes = field->storage == 'V' ? shapes[field->target].bytes : width / 8;
        if (bytes > shape->bytes - field->offset) return false;
      }
    } else if (shape->kind == 'A') {
      if (!shape->backed || shape->count || shape->axis >= target_limit || shape->element >= target_limit ||
          shape->bytes < 2 * sizeof(uint64_t) || shape->alignment < sizeof(uint64_t)) return false;
      const cod_llvm_dbmr_shape *element = &shapes[shape->element];
      if (!cod_llvm_dbmr_axis_limit(&shapes[shape->axis])) return false;
      if (element->kind != 'S' || !element->bytes || element->alignment > shape->alignment) return false;
    } else if (cod_llvm_dbmr_action(shape->kind)) {
      if (!action_profile || shape->backed || shape->bytes != 16 || shape->alignment != 8 ||
          shape->element >= target_limit || (shape->count && !shape->actions)) return false;
      const char result = shapes[shape->element].kind;
      if (result != 'S' && !cod_llvm_dbmr_brand(result)) return false;
      if (shape->kind == 'U' &&
          (shape->axis >= target_limit || !cod_llvm_dbmr_scalar_is(&shapes[shape->axis], "UInt64", 6) ||
           !cod_llvm_dbmr_scalar_is(&shapes[shape->element], "bool", 4))) return false;
      for (size_t j = 0; j < shape->count; ++j) {
        const cod_llvm_dbmr_action_choice *choice = &shape->actions[j];
        if (choice->receiver >= count || shapes[choice->receiver].kind != 'P' ||
            !shapes[choice->receiver].backed || !shapes[choice->receiver].bytes ||
            (j && shape->actions[j - 1].tag >= choice->tag)) return false;
      }
    } else if (shape->kind == 'E') {
      if (!shape->bytes || shape->bytes > 8 || (shape->bytes & (shape->bytes - 1)) ||
          (shape->count && !shape->members)) return false;
    } else if ((shape->kind != 'S' && !cod_llvm_dbmr_brand(shape->kind)) ||
               !shape->bytes || shape->count || shape->backed) {
      return false;
    }
  }
  return true;
}

static inline void cod_llvm_dbmr_encode(cod_llvm_dbmr_encoding *out, LLVMModuleRef module, uint64_t width,
                                       const cod_llvm_dbmr_shape *shapes, size_t count, bool action_profile) {
  /* v0.7.1 Regions, Layout checksums. One field is the complete
     descriptor, including the target layout, width and ordered, reachable
     shape table. Ordinals are local back references, including for cycles.
     Keep the descriptor too: a digest never overrides a known difference. */
  const char *format = action_profile ? "CoD DBMR schema 4" : "CoD DBMR schema 3";
  const char *triple = LLVMGetTarget(module), *layout = LLVMGetDataLayoutStr(module);
  const cod_llvm_dbmr_text target[] = {{triple, strlen(triple)}, {layout, strlen(layout)}};
  static const char framing[] = "\0\0\0\013data-layout" "\0\0\0\021cod-dbmr-graph-v1";
  cod_llvm_dbmr_append(out, framing, sizeof(framing) - 1);
  const size_t length_at = out->size;
  cod_llvm_dbmr_append(out, "\0\0\0\0", 4);
  cod_llvm_dbmr_append(out, format, strlen(format));
  cod_llvm_dbmr_string(out, target[0]);
  cod_llvm_dbmr_string(out, target[1]);
  cod_llvm_dbmr_word(out, width);
  cod_llvm_dbmr_word(out, count);
  for (size_t i = 0; i < count; ++i) {
    const cod_llvm_dbmr_shape *shape = &shapes[i];
    cod_llvm_dbmr_word(out, shape->bytes);
    cod_llvm_dbmr_word(out, shape->alignment);
    cod_llvm_dbmr_append(out, &shape->kind, 1);
    if (cod_llvm_dbmr_record(shape->kind)) {
      const char placement = shape->backed ? 'B' : 'I';
      cod_llvm_dbmr_append(out, &placement, 1);
      cod_llvm_dbmr_string(out, shape->module);
      cod_llvm_dbmr_string(out, shape->name);
      cod_llvm_dbmr_word(out, shape->count);
      for (size_t j = 0; j < shape->count; ++j) {
        const cod_llvm_dbmr_field *field = &shape->fields[j];
        const char flags[] = {field->storage, field->access, field->binding};
        cod_llvm_dbmr_string(out, field->name);
        cod_llvm_dbmr_append(out, flags, sizeof(flags));
        cod_llvm_dbmr_word(out, field->offset);
        cod_llvm_dbmr_word(out, field->target);
      }
    } else if (shape->kind == 'A') {
      cod_llvm_dbmr_string(out, shape->module);
      cod_llvm_dbmr_string(out, shape->name);
      cod_llvm_dbmr_word(out, shape->axis);
      cod_llvm_dbmr_word(out, shape->element);
    } else if (shape->kind == 'E') {
      cod_llvm_dbmr_string(out, shape->module);
      cod_llvm_dbmr_string(out, shape->name);
      cod_llvm_dbmr_string(out, shape->backing);
      cod_llvm_dbmr_word(out, shape->count);
      for (size_t j = 0; j < shape->count; ++j) {
        const cod_llvm_dbmr_member *member = &shape->members[j];
        cod_llvm_dbmr_string(out, member->name);
        cod_llvm_dbmr_word(out, member->code);
        cod_llvm_dbmr_string(out, member->canonical);
      }
    } else if (cod_llvm_dbmr_brand(shape->kind)) {
      cod_llvm_dbmr_string(out, shape->module);
      cod_llvm_dbmr_string(out, shape->name);
      cod_llvm_dbmr_string(out, shape->backing);
    } else if (cod_llvm_dbmr_action(shape->kind)) {
      cod_llvm_dbmr_string(out, shape->name);
      if (shape->kind == 'U') cod_llvm_dbmr_word(out, shape->axis);
      cod_llvm_dbmr_word(out, shape->element);
    } else {
      cod_llvm_dbmr_string(out, shape->name);
    }
  }
  if (out->failed || out->size - length_at - 4 > UINT32_MAX) {
    out->failed = true;
    return;
  }
  const uint32_t size = (uint32_t)(out->size - length_at - 4);
  for (unsigned i = 0; i < 4; ++i) out->bytes[length_at + i] = (char)(size >> (24 - 8 * i));
  uint8_t digest[32];
  cod_sha256(out->bytes, out->size, digest);
  cod_llvm_dbmr_append(out, digest, sizeof(digest));
}

static inline LLVMValueRef cod_llvm_dbmr_function(LLVMModuleRef module, const char *name, LLVMTypeRef type) {
  LLVMValueRef function = LLVMGetNamedFunction(module, name);
  return function ? function : LLVMAddFunction(module, name, type);
}

static inline LLVMValueRef cod_llvm_dbmr_read(LLVMBuilderRef b, LLVMTypeRef type, LLVMValueRef at) {
  LLVMValueRef read = LLVMBuildLoad2(b, type, at, "");
  LLVMSetAlignment(read, 1);
  return read;
}

static inline void cod_llvm_dbmr_visit_enum(LLVMBuilderRef b, LLVMContextRef context, LLVMValueRef visit,
                                            const cod_llvm_dbmr_shape *shape) {
  LLVMTypeRef backing = LLVMIntTypeInContext(context, (unsigned)shape->bytes * 8);
  LLVMTypeRef word = LLVMInt64TypeInContext(context);
  LLVMValueRef value = cod_llvm_dbmr_read(b, backing, LLVMGetParam(visit, 1));
  LLVMValueRef valid = LLVMConstNull(LLVMInt1TypeInContext(context));
  for (size_t i = 0; i < shape->count; ++i) {
    LLVMValueRef code = LLVMConstInt(backing, shape->members[i].code, false);
    LLVMValueRef matches = LLVMBuildICmp(b, LLVMIntEQ, value, code, "");
    valid = LLVMBuildOr(b, valid, matches, "");
  }
  LLVMBuildRet(b, LLVMBuildSelect(b, valid, LLVMConstNull(word),
      LLVMConstInt(word, COD_RUNTIME_REGION_INVALID, false), ""));
}

static inline void cod_llvm_dbmr_visit_array(LLVMBuilderRef b, LLVMContextRef context, LLVMValueRef visit,
    const cod_llvm_dbmr_shape *shape, const cod_llvm_dbmr_shape *axis,
    const cod_llvm_dbmr_shape *element, size_t ordinal, LLVMValueRef check) {
  LLVMTypeRef word = LLVMInt64TypeInContext(context);
  LLVMTypeRef ptr = LLVMPointerTypeInContext(context, 0);
  LLVMValueRef walk = LLVMGetParam(visit, 0), object = LLVMGetParam(visit, 1), base = LLVMGetParam(visit, 2);
  LLVMValueRef inline_slot = LLVMConstInt(word, 1, false);
  LLVMValueRef inline_address = LLVMBuildGEP2(b, word, object, &inline_slot, 1, "");
  LLVMValueRef displacement = cod_llvm_dbmr_read(b, word, inline_address);
  LLVMValueRef count = cod_llvm_dbmr_read(b, word, object);
  LLVMValueRef prefix = LLVMConstInt(word, shape->bytes, false);
  const uint64_t physical = (PTRDIFF_MAX - shape->bytes) / element->bytes;
  const uint64_t logical = cod_llvm_dbmr_axis_limit(axis);
  LLVMValueRef limit = LLVMConstInt(word, logical < physical ? logical : physical, false);
  LLVMValueRef inline_payload = LLVMBuildICmp(b, LLVMIntEQ, displacement, prefix, "");
  LLVMValueRef count_fits = LLVMBuildICmp(b, LLVMIntULE, count, limit, "");
  LLVMBasicBlockRef measure = LLVMAppendBasicBlockInContext(context, visit, "extent");
  LLVMBasicBlockRef invalid = LLVMAppendBasicBlockInContext(context, visit, "invalid");
  LLVMBuildCondBr(b, LLVMBuildAnd(b, inline_payload, count_fits, ""), measure, invalid);
  LLVMPositionBuilderAtEnd(b, invalid);
  LLVMBuildRet(b, LLVMConstInt(word, COD_RUNTIME_REGION_INVALID, false));
  LLVMPositionBuilderAtEnd(b, measure);
  LLVMValueRef stride = LLVMConstInt(word, element->bytes, false);
  LLVMValueRef bytes = LLVMBuildAdd(b, prefix, LLVMBuildMul(b, count, stride, ""), "");
  // The count-derived span has no further obligations for scalar elements.
  LLVMValueRef args[] = {walk, base, bytes, LLVMConstInt(word, shape->alignment, false),
                          LLVMConstInt(word, ordinal, false), LLVMConstNull(ptr)};
  LLVMBuildRet(b, LLVMBuildCall2(b, LLVMGlobalGetValueType(check), check, args, 6, ""));
}

static inline void cod_llvm_dbmr_visit_action(LLVMBuilderRef b, LLVMContextRef context, LLVMValueRef visit,
    const cod_llvm_dbmr_shape *shape, const cod_llvm_dbmr_shape *shapes, LLVMValueRef *visits,
    LLVMValueRef check, uint64_t width) {
  LLVMTypeRef word = LLVMInt64TypeInContext(context);
  LLVMValueRef owner = LLVMGetParam(visit, 0), object = LLVMGetParam(visit, 1);
  LLVMValueRef locator = cod_llvm_dbmr_read(b, LLVMIntTypeInContext(context, (unsigned)width), object);
  if (width == 32) locator = LLVMBuildZExt(b, locator, word, "");
  LLVMValueRef tag_slot = LLVMConstInt(word, 1, false);
  LLVMValueRef tag = cod_llvm_dbmr_read(b, word, LLVMBuildGEP2(b, word, object, &tag_slot, 1, ""));
  LLVMBasicBlockRef unknown = LLVMAppendBasicBlockInContext(context, visit, "unknown");
  LLVMValueRef dispatch = LLVMBuildSwitch(b, tag, unknown, (unsigned)shape->count);
  for (size_t i = 0; i < shape->count; ++i) {
    const cod_llvm_dbmr_action_choice *choice = &shape->actions[i];
    const cod_llvm_dbmr_shape *receiver = &shapes[choice->receiver];
    LLVMBasicBlockRef selected = LLVMAppendBasicBlockInContext(context, visit, "receiver");
    LLVMAddCase(dispatch, LLVMConstInt(word, choice->tag, false), selected);
    LLVMPositionBuilderAtEnd(b, selected);
    LLVMValueRef args[] = {owner, locator, LLVMConstInt(word, receiver->bytes, false),
        LLVMConstInt(word, receiver->alignment, false), LLVMConstInt(word, choice->receiver, false),
        visits[choice->receiver]};
    LLVMBuildRet(b, LLVMBuildCall2(b, LLVMGlobalGetValueType(check), check, args, 6, ""));
  }
  LLVMPositionBuilderAtEnd(b, unknown);
  LLVMBuildRet(b, LLVMConstInt(word, COD_RUNTIME_REGION_INVALID, false));
}

static inline void cod_llvm_dbmr_visit_record(LLVMBuilderRef b, LLVMContextRef context, LLVMValueRef visit,
    const cod_llvm_dbmr_shape *shape, const cod_llvm_dbmr_shape *shapes, LLVMValueRef *visits,
    LLVMValueRef check, uint64_t width) {
  LLVMTypeRef word = LLVMInt64TypeInContext(context);
  LLVMTypeRef ptr = LLVMPointerTypeInContext(context, 0);
  LLVMValueRef walk = LLVMGetParam(visit, 0), object = LLVMGetParam(visit, 1), base = LLVMGetParam(visit, 2);
  for (size_t i = 0; i < shape->count; ++i) {
    const cod_llvm_dbmr_field *field = &shape->fields[i];
    const cod_llvm_dbmr_shape *target = &shapes[field->target];
    LLVMValueRef child = visits[field->target];
    if (field->storage == 'V' && !child) continue;
    LLVMValueRef field_offset = LLVMConstInt(word, field->offset, false), target_offset;
    if (field->storage == 'V') {
      target_offset = LLVMBuildAdd(b, base, field_offset, "");
    } else {
      LLVMValueRef slot = LLVMBuildGEP2(b, LLVMInt8TypeInContext(context), object, &field_offset, 1, "");
      LLVMTypeRef edge = LLVMIntTypeInContext(context, (unsigned)width);
      target_offset = cod_llvm_dbmr_read(b, edge, slot);
      if (width == 32) target_offset = LLVMBuildZExt(b, target_offset, word, "");
    }
    LLVMBasicBlockRef next = LLVMAppendBasicBlockInContext(context, visit, "next");
    if (field->storage == 'P') {
      LLVMBasicBlockRef present = LLVMAppendBasicBlockInContext(context, visit, "present");
      LLVMBuildCondBr(b, LLVMBuildIsNull(b, target_offset, ""), next, present);
      LLVMPositionBuilderAtEnd(b, present);
    }
    LLVMValueRef args[] = {walk, target_offset, LLVMConstInt(word, target->bytes, false),
        LLVMConstInt(word, target->alignment, false), LLVMConstInt(word, field->target, false),
        child ? child : LLVMConstNull(ptr)};
    LLVMValueRef status = LLVMBuildCall2(b, LLVMGlobalGetValueType(check), check, args, 6, "");
    LLVMBasicBlockRef failure = LLVMAppendBasicBlockInContext(context, visit, "failure");
    LLVMBuildCondBr(b, LLVMBuildIsNull(b, status, ""), next, failure);
    LLVMPositionBuilderAtEnd(b, failure);
    LLVMBuildRet(b, status);
    LLVMPositionBuilderAtEnd(b, next);
  }
  LLVMBuildRet(b, LLVMConstNull(word));
}

static inline LLVMValueRef cod_llvm_emit_dbmr_schema_profile(LLVMModuleRef module, uint64_t width,
    const cod_llvm_dbmr_shape *shapes, size_t count, size_t identity_count, bool action_profile) {
  if ((width != 32 && width != 64) || !shapes || !identity_count || identity_count > count ||
      count > PTRDIFF_MAX / sizeof(LLVMValueRef) ||
      !cod_llvm_dbmr_valid_shapes(shapes, count, identity_count, width, action_profile)) return NULL;
  cod_llvm_dbmr_encoding encoded = {NULL, 0, 0, false};
  cod_llvm_dbmr_encode(&encoded, module, width, shapes, identity_count, action_profile);
  if (encoded.failed) {
    free(encoded.bytes);
    return NULL;
  }
  LLVMValueRef *visits = (LLVMValueRef *)calloc(count, sizeof(*visits));
  if (!visits) {
    free(encoded.bytes);
    return NULL;
  }
  LLVMContextRef context = LLVMGetModuleContext(module);
  LLVMBuilderRef b = LLVMCreateBuilderInContext(context);
  LLVMTypeRef word = LLVMInt64TypeInContext(context), ptr = LLVMPointerTypeInContext(context, 0);
  LLVMTypeRef visitor_inputs[] = {ptr, ptr, word};
  LLVMTypeRef visitor_type = LLVMFunctionType(word, visitor_inputs, 3, false);
  for (size_t i = 0; i < count; ++i) {
    if (!cod_llvm_dbmr_record(shapes[i].kind) && shapes[i].kind != 'E' &&
        shapes[i].kind != 'A' && !cod_llvm_dbmr_action(shapes[i].kind)) continue;
    visits[i] = LLVMAddFunction(module, "cod.dbmr.visit", visitor_type);
    LLVMSetLinkage(visits[i], LLVMInternalLinkage);
  }
  LLVMTypeRef check_inputs[] = {ptr, word, word, word, word, ptr};
  LLVMTypeRef visit_check = LLVMFunctionType(word, check_inputs, 6, false);
  LLVMValueRef check = cod_llvm_dbmr_function(module, "cod_lang_dbmr_check_target", visit_check);
  for (size_t i = 0; i < count; ++i) {
    if (!visits[i]) continue;
    LLVMPositionBuilderAtEnd(b, LLVMAppendBasicBlockInContext(context, visits[i], "entry"));
    if (shapes[i].kind == 'E') cod_llvm_dbmr_visit_enum(b, context, visits[i], &shapes[i]);
    else if (shapes[i].kind == 'A')
      cod_llvm_dbmr_visit_array(b, context, visits[i], &shapes[i], &shapes[shapes[i].axis],
                                &shapes[shapes[i].element], i, check);
    else if (cod_llvm_dbmr_action(shapes[i].kind))
      cod_llvm_dbmr_visit_action(b, context, visits[i], &shapes[i], shapes, visits, check, width);
    else cod_llvm_dbmr_visit_record(b, context, visits[i], &shapes[i], shapes, visits, check, width);
  }
  LLVMTypeRef validator_inputs[] = {ptr, word, word, word};
  LLVMValueRef validate = LLVMAddFunction(module, "cod.dbmr.validate",
                                         LLVMFunctionType(word, validator_inputs, 4, false));
  LLVMSetLinkage(validate, LLVMInternalLinkage);
  LLVMPositionBuilderAtEnd(b, LLVMAppendBasicBlockInContext(context, validate, "entry"));
  LLVMTypeRef walk_type = LLVMFunctionType(word, check_inputs, 6, false);
  LLVMValueRef walk = cod_llvm_dbmr_function(module, "cod_lang_dbmr_check_graph", walk_type);
  LLVMValueRef walk_args[] = {LLVMGetParam(validate, 0), LLVMGetParam(validate, 1), LLVMGetParam(validate, 2),
      LLVMConstInt(word, shapes[0].bytes, false), LLVMConstInt(word, shapes[0].alignment, false), visits[0]};
  LLVMBuildRet(b, LLVMBuildCall2(b, walk_type, walk, walk_args, 6, ""));
  LLVMDisposeBuilder(b);
  free(visits);
  LLVMValueRef bytes = LLVMConstStringInContext2(context, encoded.bytes, encoded.size, true);
  free(encoded.bytes);
  LLVMValueRef identity = LLVMAddGlobal(module, LLVMTypeOf(bytes), "cod.dbmr.identity");
  LLVMSetLinkage(identity, LLVMPrivateLinkage);
  LLVMSetGlobalConstant(identity, true);
  LLVMSetInitializer(identity, bytes);
  LLVMValueRef fields[] = {identity, LLVMConstInt(word, encoded.size, false), LLVMConstInt(word, shapes[0].bytes, false),
                          LLVMConstInt(word, shapes[0].alignment, false), validate};
  LLVMValueRef initializer = LLVMConstStructInContext(context, fields, 5, false);
  LLVMValueRef schema = LLVMAddGlobal(module, LLVMTypeOf(initializer), "cod.dbmr.schema");
  LLVMSetLinkage(schema, LLVMPrivateLinkage);
  LLVMSetGlobalConstant(schema, true);
  LLVMSetInitializer(schema, initializer);
  return schema;
}

static inline LLVMValueRef cod_llvm_emit_dbmr_schema(LLVMModuleRef module, uint64_t width,
    const cod_llvm_dbmr_shape *shapes, size_t count) {
  return cod_llvm_emit_dbmr_schema_profile(module, width, shapes, count, count, false);
}

#endif
