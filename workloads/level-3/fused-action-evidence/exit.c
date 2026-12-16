#include "cod_providers.h"
#include <assert.h>

static unsigned visits;
static const uint8_t source[] = {'a'};
cod_native_status cod_native_Revision_construct_impl(uint64_t *resource) {
    *resource = 1;
    return COD_NATIVE_OK;
}
void cod_native_Revision_destroy_impl(uint64_t resource) {
    assert(resource == 1 && visits == 1);
}
int cod_native_source_use_validate_impl(cod_native_Revision_borrow handle, const cod_native_source_use_arrays *views) {
    return handle.payload == 1 && views->array0.base == source;
}
cod_native_status cod_native_source_use_impl(cod_native_Revision_borrow handle, cod_native_source_use_callback run,
                                             void *loan, uint8_t *value) {
    assert(handle.payload == 1 && !visits);
    ++visits;
    const cod_native_source_use_arrays arrays = {{source, 1}};
    assert(run(loan, &arrays, value) == COD_NATIVE_HERE_PROTECTED);
    return COD_NATIVE_OK;
}
