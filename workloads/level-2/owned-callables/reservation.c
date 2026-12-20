/* Exercise controller lifetime and late failure independently of the caller. */
#include "runtime/cod_lang_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

/* The isolated controller test has no source-site table. */
const char *cod_lang_exception_site(uint64_t site) { (void)site; return NULL; }

static int fail, cells;
void *__real_malloc(size_t);
void __real_free(void *);
static void *held[16];

void *__wrap_malloc(size_t size) {
    if (size != sizeof(cod_singleton_extent)) return __real_malloc(size);
    if (fail) return NULL;
    void *p = __real_malloc(size);
    assert(p && cells < 16);
    held[cells++] = p;
    return p;
}

void __wrap_free(void *p) {
    for (int i = 0; i < cells; ++i) {
        if (held[i] == p) {
            held[i] = held[--cells];
            break;
        }
    }
    __real_free(p);
}

static void check(void *owner) {
    const int start = cells;
    fail = 1;
    assert(cod_lang_region_singleton(owner, 1, 2) == COD_RUNTIME_REGION_NO_BACKING);
    assert(cells == start);
    fail = 0;
    uint64_t a = cod_lang_region_singleton(owner, 1, 2);
    assert(a <= PTRDIFF_MAX && cells == start + 1);
    fail = 1;
    for (int i = 0; i < 100; ++i) assert(cod_lang_region_singleton(owner, 1, 2) == a);
    fail = 0;
    uint64_t b = cod_lang_region_singleton(owner, 2, 2);
    uint64_t c = cod_lang_region_singleton(owner, 1, 3);
    assert(a != b && a != c && b != c && c <= PTRDIFF_MAX && b <= PTRDIFF_MAX);
    assert(cod_lang_region_reserve(owner, 1024 * 1024, 1) <= PTRDIFF_MAX);
    assert(cod_lang_region_singleton(owner, 1, 2) == a);
    assert(cells == start + 3);
}

int main(void) {
    cod_lang_lexical_span outer = {0}, inner = {0};
    check(&outer);
    check(&inner);
    cod_lang_lexical_span_release(&inner);
    assert(cells == 3);
    cod_lang_lexical_span_release(&outer);
    assert(!cells && !outer.storage.singletons);
    for (unsigned bits = 32; bits <= 64; bits += 32) {
        void *owner = NULL;
        assert(cod_lang_graph_region_acquire(0, COD_RUNTIME_REGION_NO_LIMIT, bits, 1, 1, 0, &owner) == 0);
        check(owner);
        cod_lang_region_release(owner);
        assert(!cells);
        owner = cod_lang_region_acquire(1);
        assert(owner && cod_lang_region_singleton(owner, 1, 1) == 0);
        assert(cod_lang_region_singleton(owner, 1, 2) == COD_RUNTIME_REGION_FULL);
        assert(cells == 1 && cod_lang_region_singleton(owner, 1, 1) == 0);
        cod_lang_region_release(owner);
        assert(!cells);
    }
    printf("storage %zu span %zu entry %zu\n", sizeof(cod_region_storage),
           sizeof(cod_lang_lexical_span), sizeof(cod_singleton_extent));
}
