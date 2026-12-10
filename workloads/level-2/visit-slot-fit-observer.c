#include "cod_providers.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void) {
    for (uint64_t width = 32; width <= 64; width += 32) {
        uint64_t result = 0;
        assert(cod_native_observe_visit_slot_fit_entry(width, &result) == COD_NATIVE_OK);
        assert(result == 17);
    }
    puts("Both owner widths size and initialize VisitSlot arrays within the original offer.");
}
