// Optional GNU ld observer for CopyFailure. The three builders in creation
// order are the first copy's scratch, the outer writer and the second scratch.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

void *__real_cod_lang_lexical_builder_create(void **, const void *, const void *, uint32_t);
void *__real_cod_lang_lexical_builder_finish(void **, const void *);
int __real_cod_lang_builder_append_text(void *, const void *);
void __real_free(void *);

static void *scratch;
static unsigned created;

void *__wrap_cod_lang_lexical_builder_create(void **scope, const void *left, const void *right, uint32_t flags) {
    void *builder = __real_cod_lang_lexical_builder_create(scope, left, right, flags);
    if (++created == 3)
        scratch = builder;
    return builder;
}

int __wrap_cod_lang_builder_append_text(void *builder, const void *text) {
    if (builder == scratch && getenv("REFUSE_WRITE")) {
        fputs("refused write\n", stderr);
        return 0;
    }
    return __real_cod_lang_builder_append_text(builder, text);
}

void *__wrap_cod_lang_lexical_builder_finish(void **scope, const void *builder) {
    if (builder == scratch) {
        fputs("refused freeze\n", stderr);
        return NULL;
    }
    return __real_cod_lang_lexical_builder_finish(scope, builder);
}

void __wrap_free(void *ptr) {
    if (ptr && ptr == scratch) {
        fputs("released scratch\n", stderr);
        scratch = NULL;
    }
    __real_free(ptr);
}
