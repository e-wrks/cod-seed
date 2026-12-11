#define _GNU_SOURCE
#include "cod_providers.h"
#include <assert.h>
#include <stdio.h>
#include <sys/mman.h>

static unsigned movements;
void *__real_mremap(void *, size_t, size_t, int, ...);
void *__wrap_mremap(void *old, size_t before, size_t after, int flags, ...) {
    assert(before < after && flags == MREMAP_MAYMOVE);
    void *target = mmap(NULL, after, PROT_NONE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    assert(target != MAP_FAILED && target != old);
    assert(__real_mremap(old, before, after, flags | MREMAP_FIXED, target) == target);
    ++movements;
    return target;
}
int main(void) {
    uint64_t result = 0;
    assert(cod_native_score_entry(&result) == 0);
    assert(result == 41 && movements == 2);
    printf("%llu with %u observed moves\n", (unsigned long long)result, movements);
}
