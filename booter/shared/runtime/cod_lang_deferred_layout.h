//===--- cod_lang_deferred_layout.h - Private deferred aggregate layout --===//
#pragma once

#include <stddef.h>
#include <stdint.h>

struct cod_exception_owner;

struct cod_retained_exception {
    uint64_t category, site, requested, available, cause;
    struct cod_exception_owner *owner;
    uint64_t object;
    uint64_t bounds_start, bounds_step, bounds_format;
};

struct cod_deferred_aggregate {
    size_t retained;
    struct cod_retained_exception body;
};

static inline uint64_t cod_lang_deferred_max_members(void) {
    return ((size_t)PTRDIFF_MAX - sizeof(struct cod_deferred_aggregate)) /
        sizeof(struct cod_retained_exception);
}

static inline int cod_lang_deferred_extent_fits(uint64_t members) {
    return members <= cod_lang_deferred_max_members();
}
