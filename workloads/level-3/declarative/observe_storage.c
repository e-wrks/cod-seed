// Linux, linked only to Edits. Acquisition order in inspect and consume
// distinguishes the retained grammar from each output and parsing region.
#include "cod_region_storage.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

extern uint64_t __real_cod_lang_graph_region_acquire(uint64_t, uint64_t, uint64_t, uint64_t,
                                                     uint64_t, uint64_t, void **);
extern uint64_t __real_cod_lang_region_reserve(void *, uint64_t, uint64_t);
extern void __real_cod_lang_region_release(void *);

struct sample {
    cod_region_storage *owner;
    uint64_t width, extent, calls, requested;
};
static struct sample slots[3];
static unsigned depth, arrivals;

uint64_t __wrap_cod_lang_graph_region_acquire(uint64_t hint, uint64_t maximum, uint64_t width,
                                             uint64_t extent, uint64_t align, uint64_t workspace, void **owner) {
    uint64_t status = __real_cod_lang_graph_region_acquire(hint, maximum, width, extent, align, workspace, owner);
    if (!status) {
        if (depth >= 3 || arrivals >= 5) abort();
        slots[depth++] = (struct sample){*owner, width, extent, 0, 0};
        ++arrivals;
    }
    return status;
}

uint64_t __wrap_cod_lang_region_reserve(void *owner, uint64_t bytes, uint64_t align) {
    for (unsigned i = 0; i < depth; ++i) {
        if (slots[i].owner == owner) {
            ++slots[i].calls;
            slots[i].requested += bytes;
        }
    }
    return __real_cod_lang_region_reserve(owner, bytes, align);
}

void __wrap_cod_lang_region_release(void *owner) {
    if (!depth || slots[depth - 1].owner != owner) abort();
    const struct sample *s = &slots[--depth];
    fprintf(stderr, "%c,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%zu,%zu\n",
            "GNP"[depth], s->width, s->extent, s->calls, s->requested, s->owner->used, s->owner->capacity);
    __real_cod_lang_region_release(owner);
}
