#define _GNU_SOURCE
#include "cod_providers.h"
#include "cod_lang_runtime.h"

#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

static uint8_t token;
static void *opened_owner;
static void *live_owner;
static uintptr_t live_base;
static uint64_t saved_width;
static uint64_t live_width;
static unsigned calls;
static unsigned moves;
static unsigned releases;
static bool active;
static bool refuse;

void *__real_mremap(void *, size_t, size_t, int, ...);
void *__wrap_mremap(void *old, size_t before, size_t after, int flags, ...) {
    assert(active && calls == 2 && (uintptr_t)old == live_base);
    assert(moves++ == 0 && before < after && flags == MREMAP_MAYMOVE);
    if (refuse) {
        errno = ENOMEM;
        return MAP_FAILED;
    }
    void *target = mmap(NULL, after, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(target != MAP_FAILED && target != old);
    assert(__real_mremap(old, before, after, flags | MREMAP_FIXED, target) == target);
    return target;
}

void __real_cod_lang_region_release(void *);
void __wrap_cod_lang_region_release(void *owner) {
    assert(!active);
    if (calls == 2 && owner) {
        assert(releases < 2);
        assert(owner == (releases == 0 ? opened_owner : live_owner));
        ++releases;
    }
    __real_cod_lang_region_release(owner);
}

cod_native_status cod_native_Session_construct_impl(uint64_t *out) {
    *out = (uint64_t)(uintptr_t)&token;
    return COD_NATIVE_OK;
}

void cod_native_Session_destroy_impl(uint64_t resource) {
    assert(!active && resource == (uint64_t)(uintptr_t)&token);
}

int cod_native_inspect_validate_impl(cod_native_Session_borrow handle, const cod_native_inspect_arrays *offer) {
    return handle.payload == (uint64_t)(uintptr_t)&token &&
           offer->array0.base == &token && offer->array0.count == 1;
}

static void read_rows(cod_native_inspect_view1 saved, cod_native_inspect_view2 live,
                      cod_native_inspect_view1_field1 sheet, cod_native_inspect_view2_field1 current) {
    const uint64_t saved_kind = calls == 1 ? COD_NATIVE_REGION_DBMR_BUILDER : COD_NATIVE_REGION_DBMR_READER;
    assert(cod_native_inspect_view1_region_kind(saved) == saved_kind);
    assert(cod_native_inspect_view1_field1_region_kind(sheet) == saved_kind);
    assert(cod_native_inspect_view2_region_kind(live) == COD_NATIVE_REGION_RAM);
    assert(cod_native_inspect_view2_field1_region_kind(current) == COD_NATIVE_REGION_RAM);
    uint64_t value;
    assert(cod_native_inspect_view1_read_edition(saved, &value) && value == 1);
    assert(cod_native_inspect_view2_read_edition(live, &value) && value == 2);
    assert(cod_native_inspect_view1_read_sequence(saved, &value) && value == 41);
    assert(cod_native_inspect_view2_read_sequence(live, &value) && value == 47);
    assert(cod_native_inspect_view1_field1_read_units(sheet, &value) && value == 17);
    assert(cod_native_inspect_view2_field1_read_units(current, &value) && value == 29);
    assert(!cod_native_inspect_view1_select_related(saved).count);
    assert(!cod_native_inspect_view2_select_related(live).count);
}

cod_native_status cod_native_inspect_impl(cod_native_Session_borrow handle, cod_native_inspect_view1 saved,
                                          cod_native_inspect_view2 live, cod_native_inspect_callback resume,
                                          void *context, uint8_t *feedback) {
    assert(handle.payload == (uint64_t)(uintptr_t)&token);
    assert(!active && calls < 2 && saved.owner != live.owner && saved.offset == live.offset);
    assert(saved.storage == COD_NATIVE_STORAGE_REGION && live.storage == COD_NATIVE_STORAGE_REGION);
    assert(saved.count == 1 && live.count == 1);
    assert(cod_native_inspect_view1_ptr_bits(saved) == saved_width);
    assert(cod_native_inspect_view2_ptr_bits(live) == live_width);
    if (++calls == 1) {
        assert(access("saved.dbmr", F_OK) == -1 && errno == ENOENT);
        live_owner = live.owner;
    } else {
        assert(live.owner == live_owner && access("saved.dbmr", F_OK) == 0);
        opened_owner = saved.owner;
    }
    const cod_native_inspect_view1_field1 sheet = cod_native_inspect_view1_select_sheet(saved);
    const cod_native_inspect_view2_field1 current = cod_native_inspect_view2_select_sheet(live);
    assert(sheet.owner == saved.owner && current.owner == live.owner && sheet.count == 1 && current.count == 1);
    read_rows(saved, live, sheet, current);
    const uintptr_t saved_base = (uintptr_t)cod_lang_region_address(saved.owner, 0, 0);
    live_base = (uintptr_t)cod_lang_region_address(live.owner, 0, 0);
    const cod_native_inspect_arrays offer = {{&token, 1}};
    active = true;
    assert(resume(context, &offer, feedback) == COD_NATIVE_HERE_VALUE);
    active = false;
    assert(*feedback == (calls == 1 ? 7 : refuse ? 9 : 8));
    assert(saved_base == (uintptr_t)cod_lang_region_address(saved.owner, 0, 0));
    assert((live_base == (uintptr_t)cod_lang_region_address(live.owner, 0, 0)) == (calls == 1 || refuse));
    read_rows(saved, live, sheet, current);
    return COD_NATIVE_OK;
}

int main(int argc, char **argv) {
    assert(argc == 3);
    saved_width = strtoull(argv[1], NULL, 10);
    live_width = saved_width == 32 ? 64 : 32;
    refuse = strtoull(argv[2], NULL, 10) != 0;
    uint64_t result = 0;
    assert(cod_native_probe_entry(saved_width, live_width, &result) == COD_NATIVE_OK);
    assert(result == (refuse ? 709 : 708) && calls == 2 && moves == 1 && releases == 2);
    assert(unlink("saved.dbmr") == 0);
    puts("C distinguishes the private builder, opened catalog and live RAM backing.");
}
