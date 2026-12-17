// Image-side observer for the complete run of one caller.
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
static uint64_t requests, bytes, stress;
uint64_t __real_cod_lang_region_reserve(void *, uint64_t, uint64_t);
uint64_t __wrap_cod_lang_region_reserve(void *owner, uint64_t size, uint64_t align) {
    ++requests;
    bytes += size;
    if (size == 8388624) stress += size;
    return __real_cod_lang_region_reserve(owner, size, align);
}
__attribute__((destructor)) static void report(void) {
    fprintf(stderr, "requests %" PRIu64 " bytes %" PRIu64 " excluding stress %" PRIu64 "\n",
            requests, bytes, bytes - stress);
}
