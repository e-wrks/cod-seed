// Linux. Sample only the construction and parse of one result.
// GNU ld --wrap observes calls made by the emitted object.
#include "cod_region_storage.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <time.h>

extern uint64_t __real_cod_lang_region_reserve(void *, uint64_t, uint64_t);
extern uint64_t __real_cod_lang_graph_region_acquire(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, void **);
extern void __real_cod_lang_region_release(void *);

static uintptr_t low = UINTPTR_MAX, high;
static uint64_t samples, requested, preparation, started, elapsed, verified, iterations;
static uint64_t source_time;
static cod_region_storage *grammar, *tree, *parse;
static size_t grammar_used, grammar_capacity, parse_capacity, tree_capacity;

static size_t parsing_used, tree_used;
static unsigned phase;

static uint64_t now(void) {
    struct timespec value;
    if (clock_gettime(CLOCK_MONOTONIC, &value)) abort();
    return (uint64_t)value.tv_sec * 1000000000 + value.tv_nsec;
}

uint64_t __wrap_cod_lang_graph_region_acquire(uint64_t hint, uint64_t maximum,
                                               uint64_t width, uint64_t extent, uint64_t align,
                                               uint64_t workspace, void **owner) {
    uint64_t status = __real_cod_lang_graph_region_acquire(hint, maximum, width, extent, align, workspace, owner);
    if (!status) {
        if (phase == 10 && !grammar) grammar = *owner;
        if (phase == 30 && !tree) tree = *owner;
        if (phase == 40 && !parse) parse = *owner;
    }
    return status;
}

void __wrap_cod_lang_region_release(void *owner) {
    if (parse && owner == parse) {
        parsing_used = parse->used;
        parse_capacity = parse->capacity;
        parse = NULL;
    }
    if (grammar && owner == grammar) grammar = NULL;
    if (tree && owner == tree) tree = NULL;
    __real_cod_lang_region_release(owner);
}

uint64_t __wrap_cod_lang_region_reserve(void *owner, uint64_t bytes, uint64_t align) {
    if ((phase == 30 || phase == 40) && !iterations) {
        volatile unsigned char marker;
        uintptr_t address = (uintptr_t)&marker;
        if (address < low) low = address;
        if (address > high) high = address;
        ++samples;
        requested += bytes;
    }
    return __real_cod_lang_region_reserve(owner, bytes, align);
}

static size_t peak_kib(void) {
    FILE *status = fopen("/proc/self/status", "r");
    if (!status) abort();
    size_t peak = 0;
    char line[256];
    while (fgets(line, sizeof line, status))
        if (sscanf(line, "VmHWM: %zu kB", &peak) == 1) break;
    fclose(status);
    if (!peak) abort();
    return peak;
}

int __wrap_printf(const char *format, ...) {
    va_list args;
    va_start(args, format);
    uint64_t signal = va_arg(args, uint64_t);
    va_end(args);
    phase = signal;
    switch (signal) {
        case 5: started = now(); break;
        case 10:
            source_time = now() - started;
            started = now();
            break;
        case 20:
            preparation = now() - started;
            if (!grammar) abort();
            grammar_used = grammar->used;
            grammar_capacity = grammar->capacity;
            break;
        case 30: started = now(); break;
        case 40: break;
        case 50:
            elapsed += now() - started;
            if (parse || !tree || !parsing_used) abort();
            tree_used = tree->used;
            tree_capacity = tree->capacity;
            ++iterations;
            break;
        case 60: verified += now() - started; break;
        case 1:
            if (!iterations || !samples) abort();
            fprintf(stdout, "%" PRIuPTR ",%" PRIu64 ",%" PRIu64 ",%zu,%zu,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64
                            ",%" PRIu64 ",%zu,%zu,%zu,%zu,%zu\n",
                   high - low, samples, requested, parsing_used, tree_used, preparation, iterations, elapsed, verified,
                   source_time, grammar_used, grammar_capacity, parse_capacity, tree_capacity, peak_kib());
            break;
        default:
            fprintf(stderr, "Depth failed with status %" PRIu64 "\n", signal);
            exit(1);
    }
    return 0;
}
