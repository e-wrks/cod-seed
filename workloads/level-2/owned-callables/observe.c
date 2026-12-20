/* Count requests separately from new extents and invocation entries. */
#include "runtime/cod_lang_runtime.h"
#include <assert.h>
#include <stdio.h>

uint64_t __real_cod_lang_region_singleton(void *, uint64_t, uint64_t);
uint64_t __wrap_cod_lang_region_singleton(void *owner, uint64_t module, uint64_t declaration) {
    const cod_region_storage *region = owner;
    assert(region);
    const cod_singleton_extent *previous = region->singletons;
    uint64_t offset = __real_cod_lang_region_singleton(owner, module, declaration);
    assert(offset <= PTRDIFF_MAX);
    const cod_singleton_extent *found = region->singletons;
    while (found && (found->module != module || found->declaration != declaration)) found = found->next;
    assert(found && found->offset == offset);
    fputs(previous == region->singletons ? "reuse\n" : "new\n", stderr);
    return offset;
}
