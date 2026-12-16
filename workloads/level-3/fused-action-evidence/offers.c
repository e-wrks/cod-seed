// Two-offer seed control for native-here.cod. The generated bridge calls
// the tagged CoD supplier on the far side of this C entry.
#include "cod_providers.h"
#include <assert.h>

static const uint8_t bytes[] = {'a'};
static const uint64_t starts[] = {0};
static unsigned calls, observed, closed;

cod_native_status cod_native_Revision_construct_impl(uint64_t *resource) {
    *resource = closed + 1;
    return COD_NATIVE_OK;
}
void cod_native_Revision_destroy_impl(uint64_t resource) {
    assert(resource == closed + 1 && calls == 3 + closed);
    ++closed;
}
int cod_native_source_use_validate_impl(cod_native_Revision_borrow handle, const cod_native_source_use_arrays *views) {
    return handle.payload == closed + 1 && views->array0.base == bytes && views->array1.base == starts;
}
cod_native_status cod_native_source_use_impl(cod_native_Revision_borrow handle, cod_native_source_use_callback run,
                                             void *loan, uint8_t *value) {
    assert(handle.payload == closed + 1);
    const cod_native_source_use_arrays views = {{bytes, 1}, {starts, 1}};
    ++calls;
    cod_native_here_step step = run(loan, &views, value);
    assert(step == (calls > 2 ? COD_NATIVE_HERE_PROTECTED : COD_NATIVE_HERE_VALUE));
    return COD_NATIVE_OK;
}
cod_native_status cod_native_inspect_impl(cod_native_inspect_view0 a, cod_native_inspect_view1 b, uint8_t *value) {
    assert(a.count == 1 && b.count == 1);
    assert(*cod_native_inspect_view0_data(a) == 'a' && *cod_native_inspect_view1_data(b) == 0);
    *value = 19;
    return COD_NATIVE_OK;
}
cod_native_status cod_native_observe_impl(uint8_t feedback) {
    const uint8_t expected[] = {19, 0, 127};
    assert(observed < 3 && feedback == expected[observed]);
    ++observed;
    return COD_NATIVE_OK;
}
cod_native_status cod_native_observe_return_impl(uint64_t answer) {
    assert(answer == 41 && observed == 3 && calls == 4 && closed == 2);
    return COD_NATIVE_OK;
}
