#include "cod_providers.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>

int main(void) {
    for (uint64_t width = 32; width <= 64; width += 32) {
        uint64_t result = 0;
        cod_native_status status = cod_native_observe_generic_bounded_fit_entry(width, &result);
        printf("width=%" PRIu64 " status=%d result=%" PRIu64 "\n", width, status, result);
        assert(status == COD_NATIVE_OK && result == 17);
    }
}
