#define _GNU_SOURCE
#include "cod_providers.h"
#include <assert.h>
#include <stdint.h>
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

static void observe(cod_native_status (*entry)(uint64_t, uint64_t *), uint64_t width) {
    moves = releases = 0;
    uint64_t result = 0;
    assert(entry(width, &result) == COD_NATIVE_OK);
    assert(result == 1729 && moves == 1 && releases == 1);
}

int main(void) {
    for (uint64_t width = 32; width <= 64; width += 32) {
        observe(cod_native_observe_visit_vector_entry, width);
        observe(cod_native_observe_visit_slots_entry, width);
    }
    puts("Both owner widths preserve the byte vectors and the original and copied VisitSlots after a backing move.");
}
