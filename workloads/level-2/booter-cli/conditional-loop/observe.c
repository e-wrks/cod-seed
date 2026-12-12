#include "cod_providers.h"
#include <inttypes.h>
#include <stdio.h>

int main(void) {
    uint64_t score = 0;
    if (cod_native_score_entry(&score) != 0) return 1;
    printf("%" PRIu64 "\n", score);
    return score != 41;
}
