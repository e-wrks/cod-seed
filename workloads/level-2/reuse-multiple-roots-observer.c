#include "cod_lang_runtime.h"
#include "cod_providers.h"
#include <assert.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

uint64_t __real_cod_lang_region_reserve(void *, uint64_t, uint64_t);
void __real_cod_lang_region_release(void *);

static void *owner;
static uint64_t mode;
static uint64_t width;
static int expect_refusal;
static unsigned releases;
static unsigned refusals;
static size_t reserved;
static size_t fixed_entry_reservations;
static size_t next_mark;
#define SETUP_OBJECTS 4
static uint64_t offsets[SETUP_OBJECTS];
static uint64_t reserved_end;

static uint64_t word(uint64_t offset) {
    uint64_t value;
    const void *address = cod_lang_region_address(owner, offset, sizeof value);
    assert(address);
    memcpy(&value, address, sizeof value);
    return value;
}

static uint64_t locator(uint64_t offset) {
    if (width == 64) return word(offset);
    uint32_t value;
    const void *address = cod_lang_region_address(owner, offset, sizeof value);
    assert(address);
    memcpy(&value, address, sizeof value);
    return value;
}

uint64_t __wrap_cod_lang_region_reserve(void *actual, uint64_t bytes, uint64_t alignment) {
    const uint64_t format = cod_lang_graph_region_ptr_bits(actual);
    if (!format) return __real_cod_lang_region_reserve(actual, bytes, alignment);
    if (!reserved) owner = actual;
    assert(actual == owner && format == width);
    const uint64_t offset = __real_cod_lang_region_reserve(actual, bytes, alignment);
    if (offset == COD_RUNTIME_REGION_FULL) {
        assert(expect_refusal);
        ++refusals;
        return offset;
    }
    assert(offset != COD_RUNTIME_REGION_NO_BACKING && offset > 0);
    if (reserved < SETUP_OBJECTS) offsets[reserved] = offset;
    ++reserved;
    reserved_end = offset + bytes;
    return offset;
}

cod_native_status cod_native_note_mixed_impl(uint64_t value, uint64_t *result) {
    static const uint64_t expected[] = {13, 0, 33, 29, 0, 57};
    assert(next_mark < sizeof expected / sizeof expected[0]);
    assert(value == expected[next_mark++]);
    const uint64_t slot = offsets[2], envelope = offsets[3], cell = envelope + 8;
    assert(word(slot) == 7 && word(envelope) == 47 && word(envelope + 32) == 83);
    if (value == 13 || value == 29) {
        assert(locator(slot + 8) == cell && word(slot + 16) == 24);
        fixed_entry_reservations = reserved;
    } else {
        assert(reserved == fixed_entry_reservations);
        assert(locator(slot + 8) == 0 && word(slot + 16) == 0);
        if (value) assert(word(cell) == 1 && word(cell + 16) == value);
    }
    *result = value;
    return COD_NATIVE_OK;
}

void __wrap_cod_lang_region_release(void *actual) {
    if (actual) {
        assert(actual == owner && next_mark == (expect_refusal ? 3u : 6u));
        ++releases;
        const uint64_t root = cod_lang_graph_region_root_offset(owner);
        const uint64_t step = width / 8;
        const uint64_t slot = offsets[2], envelope = offsets[3], cell = envelope + 8;
        assert(word(slot) == 7 && word(envelope) == 47 && word(envelope + 32) == 83);
        assert(locator(root) == offsets[1] && locator(root + step) == offsets[1] &&
               locator(root + 2 * step) == slot);
        assert(locator(slot + 8) == cell && word(slot + 16) == 24);
        assert(word(cell) == 1 && word(cell + 16) == (expect_refusal ? 33u : 57u));
    }
    __real_cod_lang_region_release(actual);
}

static uint64_t run_probe(uint64_t maximum) {
    next_mark = reserved = fixed_entry_reservations = 0;
    releases = refusals = 0;
    uint64_t result = 0;
    assert(cod_native_probe_entry(mode, width, maximum, &result) == COD_NATIVE_OK);
    assert(result == (expect_refusal ? 1328u : 1329u));
    assert(releases == 1 && refusals == (unsigned)expect_refusal);
    return reserved_end;
}

int main(void) {
    for (size_t format = 0; format < 2; ++format) {
        width = format == 0 ? 32 : 64;
        for (mode = 0; mode < 2; ++mode) {
            expect_refusal = 0;
            const uint64_t limit = run_probe(4096);
            assert(run_probe(limit) == limit);
            expect_refusal = 1;
            run_probe(limit - 1);
            printf("width %" PRIu64 ", mode %" PRIu64 ", exact budget %" PRIu64 "\n", width, mode, limit);
        }
    }
    return 0;
}
