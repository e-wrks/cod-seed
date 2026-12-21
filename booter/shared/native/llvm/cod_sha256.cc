//===--- cod_sha256.cc - Compiler-side LLVM digest primitive -------------===//
#include "cod_sha256.h"
#include <llvm/ADT/ArrayRef.h>
#include <llvm/Support/SHA256.h>
#include <cstring>

void cod_sha256(const void *input, size_t length, uint8_t digest[32]) {
  const auto result = llvm::SHA256::hash({static_cast<const uint8_t *>(input), length});
  std::memcpy(digest, result.data(), result.size());
}
