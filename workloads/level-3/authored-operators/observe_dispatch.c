#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static uint64_t previous;
static unsigned phase;
static uint64_t intervals[6];

int __wrap_printf(const char *format, ...) {
    va_list args;
    va_start(args, format);
    uint64_t signal = va_arg(args, uint64_t);
    va_end(args);
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) abort();
    uint64_t now = (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
    if (phase < 7) {
        if (signal != (phase + 1) * 10) abort();
        if (phase) intervals[phase-1] = now - previous;
        previous = now;
        ++phase;
    } else {
        fprintf(stdout, "%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",
                signal, intervals[0], intervals[1], intervals[2], intervals[3], intervals[4], intervals[5]);
    }
    return 0;
}
