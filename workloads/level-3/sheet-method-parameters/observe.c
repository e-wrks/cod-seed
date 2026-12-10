#include "cod_providers.h"
#include <inttypes.h>
#include <stdio.h>

cod_native_status cod_native_report_sheet_impl(uint64_t value) {
    printf("%" PRIu64 "\n", value);
    return COD_NATIVE_OK;
}

cod_native_status cod_native_stride_prepared_impl(uint64_t value) {
    printf("prepare %" PRIu64 "\n", value);
    return COD_NATIVE_OK;
}

cod_native_status cod_native_stride_arm_entered_impl(uint64_t arm) {
    printf("arm %" PRIu64 "\n", arm);
    return COD_NATIVE_OK;
}
