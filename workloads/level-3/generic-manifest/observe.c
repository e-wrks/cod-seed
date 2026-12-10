#include "cod_providers.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static uint32_t binary32(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

int main(void) {
    uint64_t result = 0;
    if (cod_native_manifest_report_entry(&result) != COD_NATIVE_OK) return 1;
    printf("Generic manifest marker %" PRIu64 "\n", result);
    if (result != 1 || cod_native_manifest_status_entry(&result) != COD_NATIVE_OK || result != 1) return 1;

    if (cod_native_shipment_report_entry(&result) != COD_NATIVE_OK || result != 1) return 1;
    puts("Shipment overloads matched");

    float compact;
    if (cod_native_signed_zero_entry(&compact) != COD_NATIVE_OK || binary32(compact) != 0x80000000u) return 1;
    if (cod_native_subnormal_entry(&compact) != COD_NATIVE_OK || binary32(compact) != 1) return 1;

    double precise;
    if (cod_native_widened_measurement_entry(&precise) != COD_NATIVE_OK || precise != 16777216.0) return 1;
    if (cod_native_direct_measurement_entry(&precise) != COD_NATIVE_OK || precise != 16777217.0) return 1;
    puts("Manifest status, flags, and measurements matched");

    if (cod_native_compact_calibration_entry(0, &compact) != COD_NATIVE_OK || compact != 16777216.0f) return 1;
    if (cod_native_precise_calibration_entry(0, &precise) != COD_NATIVE_OK || precise != 16777217.0) return 1;
    if (cod_native_compact_calibration_entry(1, &compact) != COD_NATIVE_OK || binary32(compact) != 0x80000000u) return 1;
    if (cod_native_compact_calibration_entry(2, &compact) != COD_NATIVE_OK || compact != 16777216.0f) return 1;
    if (cod_native_precise_calibration_entry(2, &precise) != COD_NATIVE_OK || precise != 16777217.0) return 1;
    for (uint32_t at = 0; at < 2; ++at) {
        if (cod_native_archive_calibration_entry(at, 0, &precise) != COD_NATIVE_OK || precise != 16777216.0) return 1;
        if (cod_native_archive_calibration_entry(at, 1, &precise) != COD_NATIVE_OK || precise != 16777217.0) return 1;
    }
    if (cod_native_archive_calibration_entry(2, 0, &precise) != COD_NATIVE_OK || precise != 1.0) return 1;
    if (cod_native_archive_calibration_entry(2, 1, &precise) != COD_NATIVE_OK || precise != 1.0) return 1;
    puts("Generic calibration preserves the selected precision");
    return 0;
}
