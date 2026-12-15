#define _GNU_SOURCE
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/mman.h>

void *__real_mremap(void *, size_t, size_t, int, ...);

void *__wrap_mremap(void *old, size_t before, size_t after, int flags, ...) {
    assert(before < after && flags == MREMAP_MAYMOVE);
    void *destination = mmap(NULL, after, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(destination != MAP_FAILED && destination != old);
    void *moved = __real_mremap(old, before, after, flags | MREMAP_FIXED, destination);
    assert(moved == destination);
#ifdef TRACE_MOVES
    fputs(before < 1048576 && after >= 1048576 ? "large move\n" : "move\n", stderr);
#else
    if (before < 1048576 && after >= 1048576)
        puts("result region moved");
#endif
    return moved;
}
