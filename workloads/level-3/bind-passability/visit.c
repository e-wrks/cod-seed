// Test-only observer. No symbol installation is added to Ordinary.
#include "cod_providers.h"
#include <inttypes.h>
#include <stdio.h>

cod_native_status cod_native_mark_impl(uint64_t event, uint64_t *out) {
    fprintf(stderr, "visit %" PRIu64 "\n", event);
    *out = event;
    return COD_NATIVE_OK;
}
