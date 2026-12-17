// Observe only this fixture's reservation order. No generated entry address is read.
#include "cod_region_storage.h"
#include <inttypes.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>

typedef struct { uint64_t locator, tag; } Action;
typedef struct {
    cod_region_storage *owner;
    unsigned calls, holders, moves, picks;
    uint64_t requested, holder, leaf, fresh;
    Action original, changed;
} Trace;
static Trace traces[2];
uint64_t __real_cod_lang_region_reserve(void *, uint64_t, uint64_t);
void __real_cod_lang_region_release(void *);

static Action get(const Trace *t, uint64_t loc) {
    Action a;
    memcpy(&a, t->owner->bytes + loc, sizeof a);
    if (t->owner->graph_ptr_bits == 32) a.locator = (uint32_t)a.locator;
    return a;
}

uint64_t __wrap_cod_lang_region_reserve(void *owner, uint64_t bytes, uint64_t alignment) {
    cod_region_storage *g = owner;
    Trace *t = traces + (g->graph_ptr_bits == 64);
    if (!t->owner) t->owner = owner;
    assert(t->owner == owner && (g->graph_ptr_bits == 32 || g->graph_ptr_bits == 64));
    const unsigned index = t->calls++;
    // In Select, source allocates the replacement immediately after keep.
    if (bytes == 8 && t->holders) {
        Action saved = get(t,t->holder);
        if (t->holders == 1) t->original = saved;
        assert(saved.tag && saved.tag == t->original.tag && saved.locator == t->leaf);
    }
    uintptr_t before = (uintptr_t)g->bytes;
    uint64_t loc = __real_cod_lang_region_reserve(owner,bytes,alignment);
    assert(loc && loc + bytes <= g->used);
    t->requested += bytes;
    if (index == 3) t->leaf = loc;
    if (index == 4) t->fresh = loc;
    if (bytes == 16) {
        t->holder = loc;
        ++t->holders;
    } else if (bytes > 1048576) {
        assert((uintptr_t)g->bytes != before);
        ++t->moves;
        t->changed = get(t,t->holder);
        assert(t->changed.locator != t->leaf && t->changed.tag != t->original.tag);
    } else if (bytes == 32) ++t->picks;
    else assert(bytes == 8);
    return loc;
}

void __wrap_cod_lang_region_release(void *owner) {
    for (unsigned i=0; i<2; ++i) {
        const Trace *t = traces+i;
        if (t->owner != owner) continue;
        assert(t->calls == 23 && t->holders == 4 && t->moves == 4 && t->picks == 6);
        fprintf(stderr, "G%u calls %u bytes %" PRIu64 " excluding growth %" PRIu64
                " slot %zu before (%" PRIu64 ",%" PRIu64 ") replacement tag %" PRIu64
                " moves %u picks %u\n", t->owner->graph_ptr_bits,t->calls,t->requested,
                t->requested - 4*UINT64_C(8388624), sizeof(Action),t->leaf,
                t->original.tag,t->changed.tag,t->moves,t->picks);
    }
    __real_cod_lang_region_release(owner);
}
