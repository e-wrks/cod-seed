#include "cod_providers.h"
#include <stdio.h>

int main(void) {
    uint64_t result = 0;
    if (cod_native_score_entry(&result) != 0) return 2;
    printf("%llu\n", (unsigned long long)result);
    return result != 41;
}
