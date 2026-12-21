/*===--- cod_sha256.h - Compiler-side LLVM digest primitive --------------===*/
#ifndef COD_SHA256_H
#define COD_SHA256_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
#endif
void cod_sha256(const void *input, size_t length, uint8_t digest[32]);

#endif
