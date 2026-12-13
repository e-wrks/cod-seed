#include "cod_providers.h"
#include "cod_lang_runtime.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>

static int armed;
static uint64_t refused;
static unsigned replacements;

cod_native_status cod_native_refuse_growth_impl(uint64_t length, uint64_t *out) {
    assert(!armed && !refused);
    armed = 1;
    *out = length;
    return COD_NATIVE_OK;
}

uint64_t __real_cod_lang_region_reserve(void *, uint64_t, uint64_t);
uint64_t __wrap_cod_lang_region_reserve(void *owner, uint64_t bytes, uint64_t alignment) {
    // With noreuse the full vector's next reservation is its replacement.
    if (armed) {
        refused = bytes;
        armed = 0;
        return COD_RUNTIME_REGION_FULL;
    }
    uint64_t offset = __real_cod_lang_region_reserve(owner, bytes, alignment);
    if (refused && bytes == refused && offset != COD_RUNTIME_REGION_FULL) ++replacements;
    return offset;
}

typedef cod_native_status (*probe)(uint64_t, uint64_t *);

static int check(probe append, uint64_t width, uint64_t expected) {
    uint64_t result = 0;
    refused = replacements = 0;
    const cod_native_status status = append(width, &result);
    printf("width=%" PRIu64 " status=%u result=%" PRIu64 " refused_bytes=%" PRIu64 " replacements=%u\n",
           width, status, result, refused, replacements);
    return status == COD_NATIVE_OK && result == expected && refused && replacements == 1;
}

int main(void) {
    for (uint64_t width = 32; width <= 64; width += 32) {
        if (!check(cod_native_append_labels_entry, width, 82) ||
            !check(cod_native_append_visits_entry, width, 19)) return 1;
    }
    return 0;
}
