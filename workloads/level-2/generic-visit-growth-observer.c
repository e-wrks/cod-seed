#include "cod_providers.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static void check_growth(uint64_t width, uint64_t maximum, uint8_t fresh, uint64_t expected) {
    uint64_t result = 0;
    assert(cod_native_observe_generic_visit_growth_entry(width, maximum, fresh, &result) == COD_NATIVE_OK);
    assert(result == expected);
}

static void check_hits(uint64_t width, uint64_t maximum, uint64_t expected) {
    uint64_t filled = 0, raw = 0;
    assert(cod_native_observe_generic_visit_hit_entry(width, maximum, &filled) == COD_NATIVE_OK);
    assert(cod_native_observe_generic_raw_visit_hit_entry(width, maximum, &raw) == COD_NATIVE_OK);
    assert(filled == expected && raw == expected);
}

int main(void) {
    for (uint64_t width = 32; width <= 64; width += 32) {
        for (uint8_t fresh = 0; fresh <= 1; ++fresh) {
            check_growth(width, 2048, fresh, 1817);
            check_growth(width, 262144, fresh, 1717);
        }
        // The four-cell donor is already available. Reserving retirement
        // of the previous extent can still fail before the donor is taken.
        uint64_t limit = width == 32 ? 1168 : 1216;
        check_hits(width, limit, 1817);
        check_hits(width, limit + 8, 1717);
    }
    puts("Both owner widths preserve visit rows and manager state across growth and refusal.");
}
