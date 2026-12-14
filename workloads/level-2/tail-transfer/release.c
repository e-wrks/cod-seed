#include <stdio.h>
void __real_cod_lang_region_release(void *);
void __wrap_cod_lang_region_release(void *p) {
    __real_cod_lang_region_release(p);
    puts("release");
}
