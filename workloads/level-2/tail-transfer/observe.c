#include <assert.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int __wrap_printf(const char *format, ...) {
    static uintptr_t low = UINTPTR_MAX, high;
    static uint64_t samples;
    assert(strcmp(format, "%" PRIu64 "\n") == 0);
    va_list args;
    va_start(args, format);
    uint64_t value = va_arg(args, uint64_t);
    va_end(args);
    if (value == 0) {
        uintptr_t address = (uintptr_t)&value;
        if (address < low) low = address;
        if (address > high) high = address;
        ++samples;
        return 2;
    }
    int bytes = fprintf(stdout, "%" PRIu64 " samples=%" PRIu64 " span=%" PRIuPTR "\n", value, samples, high - low);
    low = UINTPTR_MAX;
    high = 0;
    samples = 0;
    return bytes;
}
