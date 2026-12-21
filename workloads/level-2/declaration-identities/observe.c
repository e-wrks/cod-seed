/* Link with --wrap=cod_sha256 to read the actual v0.7.1 key frames.
   The real LLVM function supplies every digest, unchanged. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "cod_sha256.h"

void __real_cod_sha256(const void *, size_t, uint8_t[32]);

void __wrap_cod_sha256(const void *source, size_t size, uint8_t digest[32]) {
    __real_cod_sha256(source, size, digest);
    const char *file = getenv("COD_KEY_TRACE");
    if (!file) return;
    FILE *output = fopen(file, "ab");
    if (!output) abort();
    for (size_t i = 0; i < size; ++i)
        fprintf(output, "%02x", ((const uint8_t *)source)[i]);
    fputc(' ', output);
    for (unsigned i = 0; i < 32; ++i) fprintf(output, "%02x", digest[i]);
    fputc('\n', output);
    if (fclose(output)) abort();
}
