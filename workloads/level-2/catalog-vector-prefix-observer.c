#define _GNU_SOURCE
#include "cod_providers.h"
#include "cod_lang_runtime.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>

static unsigned moves, reservations;
static uint64_t expected_size, requested_width, replacement;
static void *selected_owner;
static unsigned prefix_copies, refusals, releases;
void *__real_memcpy(void *, const void *, size_t);
void __real_cod_lang_region_release(void *);

void __wrap_cod_lang_region_release(void *owner) {
    if (owner == selected_owner) selected_owner = NULL;
    if (owner) ++releases;
    __real_cod_lang_region_release(owner);
}

void *__wrap_memcpy(void *destination, const void *source, size_t bytes) {
    if (selected_owner && bytes == 4 * (requested_width / 8) &&
        destination == cod_lang_region_address(selected_owner, replacement + 16, bytes)) {
        uint64_t entries[4] = {0};
        size_t stride = requested_width / 8;
        for (size_t index = 0; index < 4; ++index)
            __real_memcpy(&entries[index], (const unsigned char *) source + index * stride, stride);
        if (!entries[0] || !entries[1] || !entries[2] || entries[1] != entries[3] ||
            entries[0] == entries[1] || entries[1] == entries[2] || entries[0] == entries[2]) abort();
        ++prefix_copies;
    }
    return __real_memcpy(destination, source, bytes);
}

uint64_t __real_cod_lang_region_reserve(void *, uint64_t, uint64_t);
uint64_t __wrap_cod_lang_region_reserve(void *owner, uint64_t bytes, uint64_t alignment) {
    if (bytes == expected_size + requested_width / 8) {
        ++refusals;
        return COD_RUNTIME_REGION_FULL;
    }
    uint64_t offset = __real_cod_lang_region_reserve(owner, bytes, alignment);
    if (bytes == expected_size) {
        ++reservations;
        selected_owner = owner;
        replacement = offset;
    }
    return offset;
}

void *__real_mremap(void *, size_t, size_t, int, ...);

void *__wrap_mremap(void *base, size_t before, size_t after, int flags, ...) {
    if (after <= before || flags != MREMAP_MAYMOVE) abort();
    void *destination = mmap(NULL, after, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (destination == MAP_FAILED || destination == base) abort();
    if (__real_mremap(base, before, after, flags | MREMAP_FIXED, destination) != destination) abort();
    ++moves;
    return destination;
}

int main(int argc, char **argv) {
    const unsigned expected_copy = argc == 2 ? (unsigned) strtoul(argv[1], NULL, 10) : 1;
    for (uint64_t width = 32; width <= 64; width += 32) {
        moves = reservations = prefix_copies = refusals = releases = 0;
        selected_owner = NULL;
        requested_width = width;
        expected_size = 16 + 1536 * (width / 8);
        uint64_t value = 0;
        const cod_native_status status = cod_native_observe_catalog_growth_entry(width, &value);
        printf("width=%" PRIu64 " status=%u value=%" PRIu64 " moves=%u reservations=%u prefix_memcpy=%u refusals=%u releases=%u\n",
               width, status, value, moves, reservations, prefix_copies, refusals, releases);
        if (status != COD_NATIVE_OK || value != 82 || moves != 1 || reservations != 1 || prefix_copies != expected_copy ||
            refusals != 1 || releases != 1) return 1;
    }
    return 0;
}
