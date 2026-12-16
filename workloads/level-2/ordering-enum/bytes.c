#include "cod_providers.h"

cod_native_status cod_native_roundtrip_impl(int8_t value, uint8_t marker, int8_t *result) {
    if (value != -1 || marker != 255) return COD_NATIVE_FAILURE;
    *result = value;
    return COD_NATIVE_OK;
}
