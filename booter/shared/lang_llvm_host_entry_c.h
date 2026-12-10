#pragma once

#include "lang_llvm_c.h"
#include "runtime/cod_lang_runtime.h"

#include <inttypes.h>

static inline LLVMValueRef cod_llvm_stderr_printer(cod_llvm_session *session) {
  LLVMTypeRef status = LLVMInt32TypeInContext(session->context);
  LLVMTypeRef params[] = {status, LLVMPointerTypeInContext(session->context, 0)};
  LLVMValueRef printer = LLVMGetNamedFunction(session->module, "dprintf");
  return printer ? printer
      : LLVMAddFunction(session->module, "dprintf", LLVMFunctionType(status, params, 2, true));
}

static inline LLVMValueRef cod_llvm_host_runtime_call(cod_llvm_session *session, const char *name,
    LLVMTypeRef result, LLVMTypeRef *parameters, LLVMValueRef *arguments, unsigned count) {
  LLVMValueRef function = LLVMGetNamedFunction(session->module, name);
  if (!function) function = LLVMAddFunction(session->module, name, LLVMFunctionType(result, parameters, count, false));
  return LLVMBuildCall2(session->builder, LLVMGlobalGetValueType(function), function, arguments, count, "");
}

static inline void cod_llvm_host_preparation_error(cod_llvm_session *session, const char *message,
    LLVMValueRef index) {
  LLVMBuilderRef builder = session->builder;
  LLVMValueRef printer = cod_llvm_stderr_printer(session);
  LLVMValueRef args[] = {
    LLVMConstInt(LLVMInt32TypeInContext(session->context), 2, false),
    LLVMBuildGlobalStringPtr(builder, message, ""), index,
  };
  LLVMBuildCall2(builder, LLVMGlobalGetValueType(printer), printer, args, index ? 3 : 2, "");
}

static inline void cod_llvm_prepare_host_arguments(cod_llvm_session *session, LLVMValueRef main,
    LLVMValueRef prepared, LLVMBasicBlockRef ready, LLVMBasicBlockRef failed) {
  LLVMContextRef context = session->context;
  LLVMBuilderRef builder = session->builder;
  LLVMTypeRef i32 = LLVMInt32TypeInContext(context), pointer = LLVMPointerTypeInContext(session->context, 0);
  LLVMBasicBlockRef invalid = LLVMAppendBasicBlockInContext(context, main, "invalid");
  LLVMBasicBlockRef invalid_item = LLVMAppendBasicBlockInContext(context, main, "invalid.item");
  LLVMBasicBlockRef invalid_vector = LLVMAppendBasicBlockInContext(context, main, "invalid.vector");
  LLVMBasicBlockRef unavailable = LLVMAppendBasicBlockInContext(context, main, "out.of.memory");
  LLVMValueRef bad_index = LLVMBuildAlloca(builder, LLVMInt64TypeInContext(context), "bad.index");
  LLVMTypeRef snapshot_types[] = {i32, pointer, pointer, pointer};
  LLVMValueRef inputs[] = {LLVMGetParam(main, 0), LLVMGetParam(main, 1), prepared, bad_index};
  LLVMValueRef preparation = cod_llvm_host_runtime_call(session, "cod_lang_host_arguments_snapshot",
      i32, snapshot_types, inputs, 4);
  LLVMValueRef decision = LLVMBuildSwitch(builder, preparation, unavailable, 2);
  LLVMAddCase(decision, LLVMConstInt(i32, COD_HOST_ARGUMENTS_READY, false), ready);
  LLVMAddCase(decision, LLVMConstInt(i32, COD_HOST_ARGUMENTS_INVALID, false), invalid);
  LLVMPositionBuilderAtEnd(builder, invalid);
  LLVMValueRef index = LLVMBuildLoad2(builder, LLVMInt64TypeInContext(context), bad_index, "index");
  LLVMValueRef unknown = LLVMBuildICmp(builder, LLVMIntEQ, index, LLVMConstInt(LLVMInt64TypeInContext(context), UINT64_MAX, false), "");
  LLVMBuildCondBr(builder, unknown, invalid_vector, invalid_item);
  LLVMPositionBuilderAtEnd(builder, invalid_item);
  cod_llvm_host_preparation_error(session, "host argument %" PRIu64 " is invalid UTF-8\n", index);
  LLVMBuildBr(builder, failed);
  LLVMPositionBuilderAtEnd(builder, invalid_vector);
  cod_llvm_host_preparation_error(session, "invalid host argument vector\n", NULL);
  LLVMBuildBr(builder, failed);
  LLVMPositionBuilderAtEnd(builder, unavailable);
  cod_llvm_host_preparation_error(session, "host argument snapshot is out of memory\n", NULL);
  LLVMBuildBr(builder, failed);
}

static inline void cod_llvm_release_host_owner(cod_llvm_session *session, LLVMValueRef owner) {
  LLVMTypeRef pointer = LLVMPointerTypeInContext(session->context, 0);
  cod_llvm_host_runtime_call(session, "cod_lang_host_arguments_release",
      LLVMVoidTypeInContext(session->context), &pointer, &owner, 1);
}
