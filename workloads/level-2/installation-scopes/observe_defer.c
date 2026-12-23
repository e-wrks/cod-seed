/* Observe only dynamic defer records, failing the requested acquisition. */
#include "lang_intrinsic_catalog.h"
#include <stdio.h>
#include <stdlib.h>

enum {
#define CATEGORY(key, spelling, id, checked) COD_EXCEPTION_##key = id,
    COD_LANG_INTRINSIC_EXCEPTIONS(CATEGORY)
#undef CATEGORY
};

void *__real_cod_lang_defer_allocate(uint64_t bytes, uint64_t *status);
void __real_cod_lang_defer_free(void *record);

void *__wrap_cod_lang_defer_allocate(uint64_t bytes, uint64_t *status) {
    static unsigned attempt;
    const char *fail = getenv("FAIL_DEFER");
    ++attempt;
    if (fail && attempt == strtoul(fail, NULL, 10)) {
        *status = COD_EXCEPTION_out_of_memory;
        fputs("fail\n", stderr);
        return NULL;
    }
    fputs("allocate\n", stderr);
    return __real_cod_lang_defer_allocate(bytes, status);
}

void __wrap_cod_lang_defer_free(void *record) {
    fputs("free\n", stderr);
    __real_cod_lang_defer_free(record);
}
