#include <stdint.h>
#include <stdio.h>

/* Only the instrumented constructor acquires a region with this hint. */
uint64_t __real_cod_lang_graph_region_acquire(uint64_t, uint64_t, uint64_t, uint64_t,
                                              uint64_t, uint64_t, void **);

uint64_t __wrap_cod_lang_graph_region_acquire(uint64_t hint, uint64_t limit, uint64_t width,
                                              uint64_t bytes, uint64_t alignment, uint64_t workspace,
                                              void **result) {
    if (hint == 1234) fputs("ctor\n", stderr);
    return __real_cod_lang_graph_region_acquire(hint, limit, width, bytes, alignment, workspace, result);
}
