#define _GNU_SOURCE
#include "cod_providers.h"
#include "cod_lang_runtime.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <sys/mman.h>

static const uint64_t sequence_before_resume = UINT64_C(4294967337);
static const uint64_t sequence_after_resume = UINT64_C(8589934633);
static const uint64_t edited_units = UINT64_C(4294967313);
static uint8_t session_token = 7;
static void *first_owner, *second_owner;
static uintptr_t old_address;
static uint64_t first_width, second_width;
static unsigned active, moves, visits, destroyed, released;
static int refusal, abrupt;

void *__real_mremap(void *, size_t, size_t, int, ...);
void *__wrap_mremap(void *base, size_t previous, size_t next, int flags, ...) {
    assert(active && (uintptr_t)base == old_address && moves++ == 0 && next > previous && flags == MREMAP_MAYMOVE);
    if (refusal) {
        errno = ENOMEM;
        return MAP_FAILED;
    }
    void *target = mmap(NULL, next, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(target != MAP_FAILED && target != base);
    assert(__real_mremap(base, previous, next, flags | MREMAP_FIXED, target) == target);
    return target;
}

void __real_cod_lang_region_release(void *);
void __wrap_cod_lang_region_release(void *owner) {
    if (owner) {
        assert(!active && destroyed == 1 && released < 2);
        assert(owner == (released == 0 ? second_owner : first_owner));
        ++released;
    }
    __real_cod_lang_region_release(owner);
}

cod_native_status cod_native_Session_construct_impl(uint64_t *resource) {
    *resource = (uint64_t)(uintptr_t)&session_token;
    return COD_NATIVE_OK;
}

void cod_native_Session_destroy_impl(uint64_t resource) {
    assert(!active && !destroyed && !released && moves == 1);
    assert(resource == (uint64_t)(uintptr_t)&session_token);
    ++destroyed;
}

int cod_native_inspect_validate_impl(cod_native_Session_borrow handle, const cod_native_inspect_arrays *views) {
    return handle.payload == (uint64_t)(uintptr_t)&session_token &&
           views->array0.base == &session_token && views->array0.count == 1;
}

static void check_rows(cod_native_inspect_view1 first, cod_native_inspect_view4 second, uint64_t sequence) {
    uint64_t value;
    assert(cod_native_inspect_view1_read_edition(first, &value) && value == 11);
    assert(cod_native_inspect_view1_read_sequence(first, &value) && value == sequence);
    assert(cod_native_inspect_view4_read_edition(second, &value) && value == 29);
    assert(cod_native_inspect_view4_read_sequence(second, &value) && value == 47);
    const cod_native_inspect_view1_field2 related = cod_native_inspect_view1_select_related(first);
    assert(related.count == 1 && related.owner == first_owner);
    assert(cod_native_inspect_view1_field2_read_units(related, &value) && value == 31);
    const cod_native_inspect_view4_field2 absent = cod_native_inspect_view4_select_related(second);
    assert(!absent.count && !absent.offset && absent.owner == second_owner);
    const cod_native_inspect_view4_field1 sheet = cod_native_inspect_view4_select_sheet(second);
    assert(sheet.owner == second_owner && cod_native_inspect_view4_field1_read_units(sheet, &value) && value == 43);
}

static void rebind_links(cod_native_inspect_view1 row, cod_native_inspect_view2 replacement,
                         cod_native_inspect_view3 other, cod_native_inspect_view1_field1 saved,
                         cod_native_inspect_view1_field1 target) {
    const cod_native_inspect_view1_field1 foreign = cod_native_inspect_view3_select_sheet(other);
    assert(foreign.offset == saved.offset && foreign.owner != saved.owner);
    assert(cod_native_inspect_view1_field1_ptr_bits(foreign) == second_width);
    assert(!cod_native_inspect_view1_set_sheet(row, foreign));
    const cod_native_inspect_view1_field1 absent = cod_native_inspect_view1_select_archived(row);
    assert(!absent.count && !absent.offset && absent.owner == saved.owner);
    assert(!cod_native_inspect_view1_set_sheet(row, absent));
    assert(cod_native_inspect_view1_select_sheet(row).offset == saved.offset);
    assert(cod_native_inspect_view1_set_sheet(row, target));
    const cod_native_inspect_view1_field4 pinned = cod_native_inspect_view1_select_pinned(row);
    assert(pinned.owner == saved.owner && pinned.offset == saved.offset);

    const cod_native_inspect_view1_field2 prior = cod_native_inspect_view1_select_related(row);
    const cod_native_inspect_view1_field2 foreign_empty = cod_native_inspect_view3_select_related(other);
    const cod_native_inspect_view1_field2 failed = cod_native_inspect_view1_select_related((cod_native_inspect_view1){0});
    assert(!foreign_empty.count && foreign_empty.owner == foreign.owner && !failed.owner);
    assert(!cod_native_inspect_view1_set_related(row, foreign_empty));
    assert(!cod_native_inspect_view1_set_related(row, failed));
    assert(cod_native_inspect_view1_select_related(row).offset == prior.offset);

    const cod_native_inspect_view1_field2 empty = cod_native_inspect_view2_select_related(replacement);
    assert(!empty.count && empty.owner == row.owner);
    assert(cod_native_inspect_view1_set_related(row, empty));
    const cod_native_inspect_view1_field2 cleared = cod_native_inspect_view1_select_related(row);
    assert(!cleared.count && !cleared.offset && cleared.owner == row.owner);
    assert(cod_native_inspect_view1_set_related(row, cod_native_inspect_child0_write_as_const(target)));
    assert(cod_native_inspect_view1_select_related(row).offset == target.offset);
}

cod_native_status cod_native_inspect_impl(cod_native_Session_borrow handle, cod_native_inspect_view1 first,
                                          cod_native_inspect_view2 replacement, cod_native_inspect_view3 other,
                                          cod_native_inspect_view4 second, cod_native_inspect_callback resume,
                                          void *context, uint8_t *feedback) {
    assert(handle.payload == (uint64_t)(uintptr_t)&session_token);
    assert(!active && visits < 2 && first.count == 1 && second.count == 1);
    assert(first.owner == replacement.owner && other.owner == second.owner);
    if (visits++ != 0) {
        uint64_t edition;
        assert(!abrupt && first.owner == first_owner && second.owner == second_owner);
        assert(cod_native_inspect_view1_read_edition(first, &edition) && edition == (refusal ? 11 : 19));
        const cod_native_inspect_arrays offer = {{&session_token, 1}};
        assert(resume(context, &offer, feedback) == COD_NATIVE_HERE_VALUE && *feedback == 73);
        *feedback = (uint8_t)edition;
        return COD_NATIVE_OK;
    }
    assert(first.offset == second.offset);
    assert(first.owner && second.owner && first.owner != second.owner);
    assert(first.storage == COD_NATIVE_STORAGE_REGION && second.storage == COD_NATIVE_STORAGE_REGION);
    assert(!first.native_base && !second.native_base);
    assert(cod_native_inspect_view1_ptr_bits(first) == first_width);
    assert(cod_native_inspect_view4_ptr_bits(second) == second_width);
    first_owner = first.owner;
    second_owner = second.owner;
    old_address = (uintptr_t)cod_lang_region_address(first_owner, 0, 0);

    check_rows(first, second, 41);
    const cod_native_inspect_view1_field1 saved = cod_native_inspect_view1_select_sheet(first);
    const cod_native_inspect_view1_field1 target = cod_native_inspect_view2_select_sheet(replacement);
    uint64_t value;
    assert(saved.owner == first_owner && cod_native_inspect_view1_field1_read_units(saved, &value) && value == 17);
    assert(target.owner == first_owner && target.offset != saved.offset);
    assert(cod_native_inspect_view1_write_sequence(first, sequence_before_resume));
    const cod_native_inspect_arrays offer = {{&session_token, 1}};
    active = 1;
    const cod_native_here_step step = resume(context, &offer, feedback);
    assert(step == (abrupt ? COD_NATIVE_HERE_PROTECTED : COD_NATIVE_HERE_VALUE));
    if (!abrupt) assert(*feedback == (refusal ? 91 : 71));
    assert(moves == 1 && ((uintptr_t)cod_lang_region_address(first_owner, 0, 0) == old_address) == refusal);

    check_rows(first, second, sequence_before_resume);
    assert(cod_native_inspect_view1_write_sequence(first, sequence_after_resume));
    assert(cod_native_inspect_view1_field1_write_units(saved, edited_units));
    check_rows(first, second, sequence_after_resume);
    rebind_links(first, replacement, other, saved, target);
    assert(cod_native_inspect_view1_field1_read_units(saved, &value) && value == edited_units);
    const cod_native_inspect_view1_field1 current = cod_native_inspect_view1_select_sheet(first);
    assert(current.owner == saved.owner && current.offset == target.offset);
    assert(cod_native_inspect_view1_field1_read_units(current, &value) && value == 1);
    active = 0;
    return COD_NATIVE_OK;
}

static void check(uint64_t request, uint64_t expected) {
    moves = visits = destroyed = released = 0;
    uint64_t result = 0;
    assert(cod_native_probe_entry(request, first_width, second_width, &result) == COD_NATIVE_OK);
    assert(result == expected && moves == 1 && destroyed == 1 && released == 2);
    assert(visits == (abrupt ? 1 : 2));
}

int main(void) {
    for (unsigned order = 0; order != 2; ++order) {
        first_width = order ? 64 : 32;
        second_width = order ? 32 : 64;
        check(4096, 19);
        refusal = 1;
        check(4096, 11);
        refusal = 0;
        abrupt = 1;
        check(5000, 41);
        abrupt = 0;
    }
    first_width = second_width = 32;
    check(4096, 19);
    puts("C rebinds the original row to the same-owner sheet through catalog movement or refusal.");
}
