#include "cod_providers.h"

int main(void) {
    int8_t result = 41;
    if (cod_native_order_back_entry(9, 255, &result) != COD_NATIVE_BOUNDARY_ERROR || result != 41) return 1;
    if (cod_native_order_back_entry(-1, 255, &result) != COD_NATIVE_OK || result != -1) return 2;
    if (cod_native_order_back_entry(-1, 0, &result) != COD_NATIVE_OK || result != 1) return 3;
    return 0;
}
