#define _GNU_SOURCE
#include "cod_providers.h"
#include "cod_lang_runtime.h"

#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/mman.h>

static unsigned width, moved, refused, released;
static bool refuse_growth;

void *__real_mremap(void *, size_t, size_t, int, ...);
void *__wrap_mremap(void *base, size_t previous, size_t next, int flags, ...) {
    assert(base && previous < next && flags == MREMAP_MAYMOVE);
    if (refuse_growth) {
        ++refused;
        errno = ENOMEM;
        return MAP_FAILED;
    }
    void *target = mmap(NULL, next, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(target != MAP_FAILED && target != base);
    assert(__real_mremap(base, previous, next, flags | MREMAP_FIXED, target) == target);
    ++moved;
    return target;
}

void __real_cod_lang_lexical_span_release(cod_lang_lexical_span *);
void __wrap_cod_lang_lexical_span_release(cod_lang_lexical_span *span) {
    if (span->storage.bytes) {
        assert(span->storage.graph_ptr_bits == width);
        ++released;
    }
    __real_cod_lang_lexical_span_release(span);
}

static void check(uint64_t request, bool refuse, uint64_t expected) {
    refuse_growth = refuse;
    uint64_t result;
    const cod_native_status status = width == 32 ? cod_native_catalog_count_entry(request, &result)
                                                 : cod_native_archive_count_entry(request, &result);
    assert(status == COD_NATIVE_OK);
    assert(result == expected);
}

int main(void) {
    for (width = 32; width <= 64; width += 32) {
        const uint64_t count = width == 32 ? 17 : 29;
        const uint64_t accepted = count * 101;
        check(3, false, accepted);
        check(7000, false, accepted);
        check(7000, true, count);
    }
    assert(moved == 2 && refused == 2 && released == 6);
    puts("Shared reader used original records at both widths.");
}
