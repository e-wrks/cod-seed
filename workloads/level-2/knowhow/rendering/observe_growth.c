// Optional GNU ld observer for the ten-byte StringBuilder workloads.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *__real_realloc(void *, size_t);
void __real_free(void *);

static void *buffer;
static int observed;

void *__wrap_realloc(void *old, size_t size) {
    if (!old && size == 16 && !buffer) {
        buffer = __real_realloc(NULL, size);
        return buffer;
    }
    if (!old || old != buffer)
        return __real_realloc(old, size);
    if (size != 32 || observed)
        abort();
    observed = 1;
    if (getenv("REFUSE_APPEND")) {
        fputs("refused growth\n", stderr);
        return NULL;
    }
    // Keep the old block live until the new address has been selected.
    void *next = malloc(size);
    if (!next)
        abort();
    memcpy(next, old, 16);
    __real_free(old);
    buffer = next;
    fputs("moved buffer\n", stderr);
    return next;
}

void __wrap_free(void *ptr) {
    if (ptr && ptr == buffer) {
        buffer = NULL;
        if (observed) {
            fputs("released buffer\n", stderr);
            observed = 0;
        }
    }
    __real_free(ptr);
}
