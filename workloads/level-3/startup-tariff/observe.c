#include "cod_providers.h"
#include <inttypes.h>
#include <stdio.h>

cod_native_status cod_native_mark_impl(uint64_t value) {
    printf("%" PRIu64 "\n", value);
    return COD_NATIVE_OK;
}

cod_native_status cod_native_mark_snapshot_impl(uint64_t value) {
    return cod_native_mark_impl(value);
}
