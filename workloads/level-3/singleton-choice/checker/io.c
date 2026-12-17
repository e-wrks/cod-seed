// The checker uses one input stream, one stream for admitted code, and diagnostics.
#include "cod_providers.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

cod_native_status cod_native_readByte_impl(uint64_t *value) {
    int c = getchar();
    if (ferror(stdin)) return COD_NATIVE_FAILURE;
    *value = c == EOF ? 256 : (uint64_t)c;
    return COD_NATIVE_OK;
}
cod_native_status cod_native_putByte_impl(uint64_t byte) {
    return putchar((int)byte) == EOF ? COD_NATIVE_FAILURE : COD_NATIVE_OK;
}
cod_native_status cod_native_errByte_impl(uint64_t byte) {
    return fputc((int)byte, stderr) == EOF ? COD_NATIVE_FAILURE : COD_NATIVE_OK;
}


// The closed driver's link inputs are independent of the declaration stream.
cod_native_status cod_native_driverByte_impl(uint64_t index, uint64_t *value) {
    const char *text = getenv("CHOICE_DRIVER");
    if (!text || index >= strlen(text)) return COD_NATIVE_FAILURE;
    *value = (unsigned char)text[index];
    return COD_NATIVE_OK;
}
