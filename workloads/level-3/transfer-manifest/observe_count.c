#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// CheckByteCount prints one start marker and four checked UInt64 sums.
int __wrap_printf(const char *format, ...) {
    static unsigned phase;
    static uint64_t start, samples[4];
    va_list args;
    va_start(args, format);
    uint64_t value = va_arg(args, uint64_t);
    va_end(args);
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) abort();
    uint64_t now = (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
    if (phase > 4 || value != (phase ? 2097104 : 10)) abort();
    if (phase) samples[phase - 1] = now - start;
    if (phase == 4)
        fprintf(stdout, "%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",
                samples[0], samples[1], samples[2], samples[3]);
    ++phase;
    start = now;
    return 0;
}
