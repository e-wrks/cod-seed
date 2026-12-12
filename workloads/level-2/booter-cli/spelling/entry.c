#include <stdint.h>
#include <stdio.h>
#include <inttypes.h>
#include "cod_providers.h"
int main(void) {
    uint64_t result = 0;
    if (cod_native_spelling_entry(&result) != COD_NATIVE_OK) return 2;
    printf("%" PRIu64 "\n", result);
    return result != 41;
}
