#define _GNU_SOURCE
#include "cod_providers.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <sys/mman.h>

static unsigned attempts, moved;
static int refuse;
void *__real_mremap(void *, size_t, size_t, int, ...);
void *__wrap_mremap(void *old, size_t before, size_t after, int flags, ...) {
    assert(before < after && flags == MREMAP_MAYMOVE);
    ++attempts;
    if (refuse) { errno = ENOMEM; return MAP_FAILED; }
    void *target = mmap(NULL, after, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(target != MAP_FAILED && target != old);
    assert(__real_mremap(old, before, after, flags | MREMAP_FIXED, target) == target);
    ++moved;
    return target;
}
int main(void) {
    for (uint64_t width = 32; width <= 64; width += 32) {
        for (refuse = 0; refuse < 2; ++refuse) {
            uint64_t result = 0;
            attempts = moved = 0;
            cod_native_status status = cod_native_manifest_title_entry(width, &result);
            printf("width %llu refusal %d result %llu attempts %u moved %u\n",
                (unsigned long long)width, refuse, (unsigned long long)result, attempts, moved);
            assert(status == COD_NATIVE_OK && result == (refuse ? 83 : 81));
            assert(attempts == (1) && moved == (refuse ? 0 : 1));
        }
    }
}
