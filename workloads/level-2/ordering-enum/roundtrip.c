#include "cod_providers.h"

#ifndef CODE_TYPE
#define CODE_TYPE int32_t
#define CODE_MIN INT32_MIN
#define CODE_MAX INT32_MAX
#endif

static unsigned calls;
static cod_native_status transport = COD_NATIVE_OK;

cod_native_status cod_native_roundtrip_impl(CODE_TYPE input, CODE_TYPE *result) {
    ++calls;
    *result = input == 0 ? 9 : input;
    return transport;
}

#ifdef CHECK_BOUNDARY
int main(void) {
    CODE_TYPE result = 41;
    if (cod_native_roundtrip_call(9, &result) != COD_NATIVE_BOUNDARY_ERROR ||
        calls != 0 || result != 41) return 1;
    if (cod_native_roundtrip_call(0, &result) != COD_NATIVE_BOUNDARY_ERROR ||
        calls != 1 || result != 41) return 2;
    transport = COD_NATIVE_FAILURE;
    if (cod_native_roundtrip_call(-1, &result) != COD_NATIVE_BOUNDARY_ERROR ||
        calls != 2 || result != 41) return 3;
    transport = COD_NATIVE_OK;
    if (cod_native_roundtrip_call(CODE_MIN, &result) != COD_NATIVE_OK ||
        calls != 3 || result != CODE_MIN) return 4;
    if (cod_native_roundtrip_call(CODE_MAX, &result) != COD_NATIVE_OK ||
        calls != 4 || result != CODE_MAX) return 5;
    return 0;
}
#endif
