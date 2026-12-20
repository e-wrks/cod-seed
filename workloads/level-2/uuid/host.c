/* Replace only the host primitive at link time. Check all output bits,
   including the six requested by UUID v4, and a failing host call. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

int __wrap_getentropy(void *data, size_t size) {
    static unsigned calls;
    if (size != 16) return -1;
    memset(data, calls == 0 ? 0 : 255, size);
    return ++calls > 2 ? -1 : 0;
}
