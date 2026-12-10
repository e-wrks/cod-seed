#define _GNU_SOURCE
#include "cod_providers.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>

static unsigned moved, destroyed;

void *__real_mremap(void *, size_t, size_t, int, ...);
void *__wrap_mremap(void *old, size_t before, size_t after, int flags, ...) {
    assert(moved++ == 0 && before < after && flags == MREMAP_MAYMOVE);
    void *target = mmap(NULL, after, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(target != MAP_FAILED && target != old);
    assert(__real_mremap(old, before, after, flags | MREMAP_FIXED, target) == target);
    return target;
}

cod_native_status cod_native_Session_construct_impl(uint64_t *resource) {
    *resource = 19;
    return COD_NATIVE_OK;
}
void cod_native_Session_destroy_impl(uint64_t resource) {
    assert(resource == 19 && destroyed++ == 0);
}
int cod_native_report_validate_impl(cod_native_Session_borrow handle, const cod_native_report_arrays *views) {
    return handle.payload == 19 && views->array0.storage == COD_NATIVE_STORAGE_LEXICAL;
}
static uintptr_t read_rows(cod_native_report_view1 view) {
    assert(view.storage == COD_NATIVE_STORAGE_LEXICAL && view.offset == 32 && view.owner && view.count == 2);
    const uint64_t *rows = cod_native_report_view1_data(view);
    assert(rows && rows[0] == UINT64_C(4294967313) && rows[1] == UINT64_C(4294967327));
    return (uintptr_t)rows;
}
cod_native_status cod_native_report_impl(cod_native_Session_borrow session, cod_native_report_view1 view,
    cod_native_report_callback run, void *context, uint8_t *value) {
    assert(session.payload == 19 && moved == 0);
    const uintptr_t before = read_rows(view);
    const cod_native_report_arrays offer = {view};
    assert(run(context, &offer, value) == COD_NATIVE_HERE_VALUE && *value == 1);
    assert(moved == 1 && read_rows(view) != before);
    return COD_NATIVE_OK;
}
int main(void) {
    uint64_t result = 0;
    assert(cod_native_probe_entry(&result) == COD_NATIVE_OK && result == 43 && destroyed == 1);
    puts("the original 64-bit rows survive a lexical move");
}
