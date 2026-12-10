#define _GNU_SOURCE
#include "cod_providers.h"
#include "cod_lang_runtime.h"

#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>

static bool refuse;
static unsigned remapped;
static unsigned refused;
static unsigned released;

void *__real_mremap(void *, size_t, size_t, int, ...);
void *__wrap_mremap(void *old, size_t before, size_t after, int flags, ...) {
    assert(flags == MREMAP_MAYMOVE && before < after);
    if (refuse) {
        ++refused;
        errno = ENOMEM;
        return MAP_FAILED;
    }
    void *target = mmap(NULL, after, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(target != MAP_FAILED && target != old);
    assert(__real_mremap(old, before, after, flags | MREMAP_FIXED, target) == target);
    ++remapped;
    return target;
}

void __real_cod_lang_lexical_span_release(cod_lang_lexical_span *);
void __wrap_cod_lang_lexical_span_release(cod_lang_lexical_span *span) {
    assert(span->storage.bytes);
    ++released;
    __real_cod_lang_lexical_span_release(span);
}

static void check(bool fail, uint64_t request, uint64_t catalog, uint64_t archive) {
    refuse = fail;
    uint64_t result;
    assert(cod_native_catalog_count_entry(request, &result) == COD_NATIVE_OK && result == catalog);
    assert(cod_native_archive_count_entry(request, &result) == COD_NATIVE_OK && result == archive);
}

int main(void) {
    check(false, 3, 1717, 2929);
    assert(remapped == 0 && refused == 0 && released == 2);
    check(false, 7000, 1717, 2929);
    assert(remapped == 2 && refused == 0 && released == 4);
    check(true, 7000, 17, 29);
    assert(remapped == 2 && refused == 2 && released == 6);
    puts("Both lexical catalogs kept their selected records and released each span once.");
}
