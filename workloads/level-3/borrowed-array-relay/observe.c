#define _GNU_SOURCE
#include "cod_providers.h"
#include "cod_lang_runtime.h"
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>

static unsigned offers, attempts, moved, destroyed, released;
static bool refuse, regional;
static const void *observed_owner;

void *__real_mremap(void *, size_t, size_t, int, ...);
void *__wrap_mremap(void *old, size_t before, size_t after, int flags, ...) {
    assert((regional || observed_owner) && before < after && flags == MREMAP_MAYMOVE);
    ++attempts;
    if (refuse) {
        errno = ENOMEM;
        return MAP_FAILED;
    }
    void *target = mmap(NULL, after, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(target != MAP_FAILED && target != old);
    assert(__real_mremap(old, before, after, flags | MREMAP_FIXED, target) == target);
    ++moved;
    return target;
}

void __real_cod_lang_lexical_span_release(cod_lang_lexical_span *);
void __wrap_cod_lang_lexical_span_release(cod_lang_lexical_span *span) {
    if (span == observed_owner) assert(destroyed == 1 && released++ == 0);
    __real_cod_lang_lexical_span_release(span);
}

cod_native_status cod_native_Session_construct_impl(uint64_t *resource) {
    *resource = 19;
    return COD_NATIVE_OK;
}

void cod_native_Session_destroy_impl(uint64_t resource) {
    assert(resource == 19 && destroyed++ == 0);
}

int cod_native_observe_validate_impl(cod_native_Session_borrow handle, const cod_native_observe_arrays *views) {
    return handle.payload == 19 && views->array0.storage == COD_NATIVE_STORAGE_LEXICAL;
}

cod_native_status cod_native_observe_impl(cod_native_Session_borrow session, cod_native_observe_view1 view,
    cod_native_observe_callback run, void *context, uint8_t *feedback) {
    assert(session.payload == 19 && offers++ == 0 && attempts == 0);
    assert(view.storage == COD_NATIVE_STORAGE_LEXICAL && view.owner && view.offset && view.count == 1);
    const uint8_t *marker = cod_native_observe_view1_data(view);
    assert(marker && marker[0] == 37);
    observed_owner = view.owner;
    const cod_native_observe_arrays offer = {view};
    assert(run(context, &offer, feedback) == COD_NATIVE_HERE_VALUE && *feedback == 1);
    return COD_NATIVE_OK;
}

static void expect_lexical(bool second, uint64_t count, bool again, bool reject, unsigned growth_attempts) {
    offers = attempts = moved = destroyed = released = 0;
    observed_owner = NULL;
    refuse = reject;
    uint64_t result = 0;
    assert(cod_native_probe_relay_entry(second, count, again, &result) == COD_NATIVE_OK);
    assert(result == (second ? 29 : 17));
    assert(attempts == growth_attempts && moved == (reject ? 0 : growth_attempts));
    assert(offers == 1 && destroyed == 1 && released == 1);
    observed_owner = NULL;
}

int main(void) {
    for (unsigned second = 0; second < 2; ++second) {
        expect_lexical(second, 8, false, false, 0);
        expect_lexical(second, 8192, false, false, 1);
        expect_lexical(second, 8192, false, true, 1);
        expect_lexical(second, 8192, true, false, 2);
        refuse = false;
        for (unsigned width = 32; width <= 64; width += 32) {
            uint64_t result = 0;
            regional = true;
            attempts = moved = 0;
            assert(cod_native_probe_region_entry(second, width, &result) == COD_NATIVE_OK);
            assert(result == (second ? 29 : 17) && attempts == 1 && moved == 1);
            regional = false;
        }
        uint64_t stable = 0;
        attempts = 0;
        assert(cod_native_probe_stable_entry(second, &stable) == COD_NATIVE_OK);
        assert(stable == (second ? 29 : 17) && attempts == 0);
    }
    puts("borrowed sheet rows survive cleanup and backing movement");
}
