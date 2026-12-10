#define _GNU_SOURCE
#include "cod_providers.h"
#include <assert.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/mman.h>

static unsigned moves;
static unsigned releases;

void *__real_mremap(void *, size_t, size_t, int, ...);
void __real_cod_lang_region_release(void *);

void *__wrap_mremap(void *base, size_t previous, size_t next, int flags, ...) {
    assert(next > previous && flags == MREMAP_MAYMOVE);
    void *target = mmap(NULL, next, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(target != MAP_FAILED && target != base);
    void *moved = __real_mremap(base, previous, next, flags | MREMAP_FIXED, target);
    assert(moved == target);
    ++moves;
    return moved;
}

void __wrap_cod_lang_region_release(void *owner) {
    if (owner) ++releases;
    __real_cod_lang_region_release(owner);
}

int main(void) {
    for (uint64_t width = 32; width <= 64; width += 32) {
        uint64_t result = 0;
        cod_native_status status = cod_native_observe_visit_prefix_entry(width, 96 - width, &result);
        printf("prefix=%" PRIu64 "/%" PRIu64 " status=%d result=%" PRIu64 "\n", width, 96 - width, status, result);
        assert(status == COD_NATIVE_OK && result == 17);
        for (bool refusal = false;; refusal = true) {
            releases = moves = 0;
            status = cod_native_observe_visit_growth_entry(width, refusal ? 4096 : 262144, &result);
            printf("growth=%" PRIu64 " refusal=%d status=%d result=%" PRIu64 " moves=%u releases=%u\n",
                   width, refusal, status, result, moves, releases);
            assert(status == COD_NATIVE_OK && result == (refusal ? 1817 : 1717));
            assert(moves == (unsigned)!refusal && releases == 1);
            status = cod_native_observe_prefix_bounds_entry(width, refusal, &result);
            assert(status == COD_NATIVE_OK && result == 17);
            if (refusal) break;
        }
    }
}
