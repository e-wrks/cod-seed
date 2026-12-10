#define _GNU_SOURCE
#include "cod_providers.h"
#include "cod_lang_runtime.h"

#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/mman.h>

static uint8_t token = 7;
static const cod_lang_lexical_span *lexical_owner;
static void *regional_owner;
static uintptr_t before;
static unsigned moved, refused, destroyed, spans, regions;
static bool active, refuse, abrupt;
static uint64_t width;

void *__real_mremap(void *, size_t, size_t, int, ...);
void *__wrap_mremap(void *base, size_t previous, size_t next, int flags, ...) {
    assert(active && (uintptr_t)base == before && previous < next && flags == MREMAP_MAYMOVE);
    if (refuse) {
        ++refused;
        errno = ENOMEM;
        return MAP_FAILED;
    }
    void *target = mmap(NULL, next, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(target != MAP_FAILED && target != base);
    assert(__real_mremap(base, previous, next, flags | MREMAP_FIXED, target) == target);
    ++moved;
    return target;
}

void __real_cod_lang_lexical_span_release(cod_lang_lexical_span *);
void __wrap_cod_lang_lexical_span_release(cod_lang_lexical_span *span) {
    if (span->storage.bytes) {
        assert(!active && destroyed == spans + 1 && span == lexical_owner);
        ++spans;
    }
    __real_cod_lang_lexical_span_release(span);
}

void __real_cod_lang_region_release(void *);
void __wrap_cod_lang_region_release(void *owner) {
    if (owner == regional_owner) {
        assert(!active && destroyed == regions + 1);
        ++regions;
    }
    __real_cod_lang_region_release(owner);
}

cod_native_status cod_native_Session_construct_impl(uint64_t *resource) {
    *resource = 73;
    return COD_NATIVE_OK;
}

void cod_native_Session_destroy_impl(uint64_t resource) {
    assert(resource == 73 && !active);
    ++destroyed;
}

int cod_native_inspect_validate_impl(cod_native_Session_borrow handle,
                                    const cod_native_inspect_arrays *views) {
    return handle.payload == 73 && views->array0.base == &token && views->array0.count == 1;
}

cod_native_status cod_native_inspect_impl(cod_native_Session_borrow handle, cod_native_inspect_view1 current,
    cod_native_inspect_view2 replacement, cod_native_inspect_view3 foreign,
    cod_native_inspect_callback run, void *context, uint8_t *value) {
    assert(handle.payload == 73 && !active);
    assert(!current.native_base && current.count == 1 && current.owner && current.offset > 0);
    assert(current.storage == COD_NATIVE_STORAGE_LEXICAL && cod_native_inspect_view1_ptr_bits(current) == 32);
    assert(replacement.storage == current.storage && replacement.owner == current.owner);
    assert(foreign.storage == COD_NATIVE_STORAGE_REGION && foreign.owner != current.owner);
    assert(cod_native_inspect_view3_ptr_bits(foreign) == width);
    assert(cod_native_inspect_view3_region_kind(foreign) == COD_NATIVE_REGION_RAM);
    lexical_owner = current.owner;
    regional_owner = foreign.owner;
    cod_native_inspect_view1_field0 saved = cod_native_inspect_view1_select_sheet(current);
    assert(saved.owner == current.owner && saved.storage == current.storage && saved.offset > 0);
    assert(cod_native_inspect_view1_field0_ptr_bits(saved) == 32);
    uint64_t data;
    assert(cod_native_inspect_view1_field0_read_units(saved, &data) && data == 17);
    assert(cod_native_inspect_view1_read_sequence(current, &data) && data == 11);
    before = (uintptr_t)lexical_owner->storage.bytes;
    active = true;
    const cod_native_inspect_arrays views = { .array0 = { &token, 1 } };
    const cod_native_here_step step = run(context, &views, value);
    active = false;
    assert(cod_native_inspect_view1_field0_read_units(saved, &data) && data == 17);
    assert(cod_native_inspect_view1_read_sequence(current, &data) && data == 11);
    assert(cod_native_inspect_view3_read_sequence(foreign, &data) && data == 47);
    if (abrupt) {
        assert(step == COD_NATIVE_HERE_PROTECTED);
        return COD_NATIVE_OK;
    }
    assert(step == COD_NATIVE_HERE_VALUE && *value == (refuse ? 91 : 7));
    const cod_native_inspect_view2_field0 next = cod_native_inspect_view2_select_sheet(replacement);
    const cod_native_inspect_view3_field0 other = cod_native_inspect_view3_select_sheet(foreign);
    assert(cod_native_inspect_view3_field0_read_units(other, &data) && data == 43);
    assert(other.offset == next.offset);
    assert(!cod_native_inspect_view1_set_related(current, other));
    assert(cod_native_inspect_view1_field1_read_units(cod_native_inspect_view1_select_related(current), &data) && data == 29);
    const cod_native_inspect_view2_field1 absent = cod_native_inspect_view2_select_related(replacement);
    assert(absent.owner == current.owner && absent.storage == current.storage && !absent.count && !absent.offset);
    assert(cod_native_inspect_view1_set_related(current, absent));
    assert(!cod_native_inspect_view1_field1_valid(cod_native_inspect_view1_select_related(current)));
    assert(cod_native_inspect_view1_set_sheet(current, next));
    assert(cod_native_inspect_view1_field0_write_units(saved, 31));
    assert(cod_native_inspect_view1_field0_read_units(cod_native_inspect_view1_select_sheet(current), &data) && data == 29);
    return COD_NATIVE_OK;
}

static void check(uint64_t requested, bool fail, bool early_return, uint64_t expected) {
    refuse = fail;
    abrupt = early_return;
    uint64_t result;
    assert(cod_native_probe_entry(requested, width, &result) == COD_NATIVE_OK);
    assert(result == expected);
}

int main(void) {
    for (width = 32; width <= 64; width += 32) {
        check(3, false, false, 29317);
        check(7000, false, false, 29317);
        check(7000, true, false, 29401);
        check(5000, false, true, 41);
    }
    assert(moved == 4 && refused == 2 && destroyed == 8 && spans == 8 && regions == 8);
    puts("C keeps lexical catalog rows and their selected sheets through movement, refusal and cleanup.");
}
