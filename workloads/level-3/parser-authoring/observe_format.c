// Optional Linux link observer. Count calls from linked objects, including
// each requested growth of a buffer. These are cumulative, not live bytes.
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

static size_t builders, strings, requests, bytes;
extern void *__real_cod_lang_lexical_builder_create(void **, const void *, const void *, uint32_t);
extern void *__real_cod_lang_lexical_builder_finish(void **, const void *);
extern void *__real_malloc(size_t);
extern void *__real_calloc(size_t, size_t);
extern void *__real_realloc(void *, size_t);

void *__wrap_cod_lang_lexical_builder_create(void **owner, const void *left, const void *right, uint32_t kinds) {
    ++builders;
    return __real_cod_lang_lexical_builder_create(owner, left, right, kinds);
}
void *__wrap_cod_lang_lexical_builder_finish(void **owner, const void *builder) {
    ++strings;
    return __real_cod_lang_lexical_builder_finish(owner, builder);
}
static void record(size_t size) {
    ++requests;
    bytes += size;
}
void *__wrap_malloc(size_t n) { record(n); return __real_malloc(n); }
void *__wrap_calloc(size_t count, size_t size) { record(count * size); return __real_calloc(count, size); }
void *__wrap_realloc(void *p, size_t n) { record(n); return __real_realloc(p, n); }

__attribute__((destructor)) static void report(void) {
    fprintf(stderr, "builders=%zu finished=%zu requests=%zu bytes=%zu\n", builders, strings, requests, bytes);
}
