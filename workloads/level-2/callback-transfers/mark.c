#include "cod_providers.h"
#include <inttypes.h>
#include <stdio.h>

cod_native_status cod_native_entered_impl(uint64_t size) {
    printf("mapped %" PRIu64 "\n", size);
    return COD_NATIVE_OK;
}
