#include "cod_providers.h"

static unsigned calls;

cod_native_status cod_native_roundtrip_impl(int32_t input, int32_t *result) {
    ++calls;
    *result = input == 0 ? 9 : input;
    return COD_NATIVE_OK;
}

#ifdef CHECK_BOUNDARY
int main(void) {
    int32_t result = 41;
    if (cod_native_roundtrip_call(9, &result) != COD_NATIVE_BOUNDARY_ERROR ||
        calls != 0 || result != 41) return 1;
    if (cod_native_roundtrip_call(0, &result) != COD_NATIVE_BOUNDARY_ERROR ||
        calls != 1 || result != 41) return 2;
    if (cod_native_roundtrip_call(INT32_MIN, &result) != COD_NATIVE_OK ||
        calls != 2 || result != INT32_MIN) return 3;
    if (cod_native_roundtrip_call(INT32_MAX, &result) != COD_NATIVE_OK ||
        calls != 3 || result != INT32_MAX) return 4;
    return 0;
}
#endif
