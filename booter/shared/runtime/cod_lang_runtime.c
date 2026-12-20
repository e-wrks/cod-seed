#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE 1
#endif
#if defined(__unix__) || defined(__APPLE__)
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE 1
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE 1
#endif
#include <sys/mman.h>
#include <unistd.h>
#endif

#include "cod_lang_runtime.h"
#include "cod_lang_deferred_layout.h"
#include "cod_lang_host_launch.h"

#include "../include/cod_utf8.h"
#include "../lang_intrinsic_catalog.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__)
#include <fcntl.h>
#include <limits.h>
#include <sys/stat.h>
#endif

enum cod_exception_category {
#define COD_RUNTIME_CATEGORY(key, spelling, id, checked) COD_EXCEPTION_##key = id,
    COD_LANG_INTRINSIC_EXCEPTIONS(COD_RUNTIME_CATEGORY)
#undef COD_RUNTIME_CATEGORY
};

static const char *const cod_exception_names[] = {
#define COD_RUNTIME_NAME(key, spelling, id, checked) #spelling,
    COD_LANG_INTRINSIC_EXCEPTIONS(COD_RUNTIME_NAME)
#undef COD_RUNTIME_NAME
};

struct cod_cause {
    uint64_t category, site, requested, available, cause;
};

struct cod_cause_history {
    struct cod_cause *records;
    size_t size, capacity;
};

/* One-based cause handles remain valid across backing allocation and relocation. */
#ifdef __cplusplus
static thread_local struct cod_cause_history cod_causes;
#else
static _Thread_local struct cod_cause_history cod_causes;
#endif

static void print_site(uint64_t site) {
    const char *context = cod_lang_exception_site(site);
    if (context)
        fprintf(stderr, "%s: ", context);
}

void cod_lang_exception_finish(void)
#ifdef __cplusplus
    noexcept
#endif
{
    free(cod_causes.records);
    cod_causes.records = NULL;
    cod_causes.size = 0;
    cod_causes.capacity = 0;
}

void cod_lang_fail(const char *message) {
    fprintf(stderr, "%s\n", message);
    cod_lang_exception_finish();
    exit(70);
}

static void *allocate(uint64_t bytes, uint64_t *status) {
    void *backing = bytes <= SIZE_MAX ? malloc((size_t)bytes) : NULL;
    if (!backing)
        status[0] = COD_EXCEPTION_out_of_memory;
    return backing;
}

static uint64_t callable_bytes(const void *image) {
    uint64_t bytes;
    memcpy(&bytes, image, sizeof(bytes));
    return bytes;
}

void *cod_lang_callable_create(uint64_t fixed, uint64_t count, void *const *children,
                               const uint64_t *offsets, uint64_t *status) {
    if (fixed > SIZE_MAX) {
        status[0] = COD_EXCEPTION_out_of_memory;
        return NULL;
    }
    uint64_t bytes = fixed;
    for (uint64_t i = 0; i < count; ++i) {
        if (!children[i])
            continue;
        uint64_t child_bytes = callable_bytes(children[i]);
        if (child_bytes > SIZE_MAX - bytes) {
            status[0] = COD_EXCEPTION_out_of_memory;
            return NULL;
        }
        bytes += child_bytes;
    }
    unsigned char *image = (unsigned char *)allocate(bytes, status);
    if (!image)
        return NULL;
    memcpy(image, &bytes, sizeof(bytes));

    uint64_t position = fixed;
    for (uint64_t i = 0; i < count; ++i) {
        uint64_t child_position = 0;
        if (children[i]) {
            uint64_t child_bytes = callable_bytes(children[i]);
            child_position = position;
            memcpy(image + position, children[i], (size_t)child_bytes);
            position += child_bytes;
        }
        memcpy(image + offsets[i], &child_position, sizeof(child_position));
    }
    return image;
}

void *cod_lang_callable_copy(const void *source, uint64_t *status) {
    uint64_t bytes = callable_bytes(source);
    void *image = allocate(bytes, status);
    if (image)
        memcpy(image, source, (size_t)bytes);
    return image;
}

void cod_lang_callable_free(void *image) {
    free(image);
}

void *cod_lang_defer_allocate(uint64_t bytes, uint64_t *status) {
    return allocate(bytes, status);
}

void cod_lang_defer_free(void *record) {
    free(record);
}

struct cod_exception_owner {
    cod_region_storage storage;
    cod_region_extent root;
    struct cod_exception_owner *release_next;
    size_t identity_pins;
    int retired;
    int aggregate;
};

void *cod_lang_acquire_exception_region(uint64_t capacity, uint64_t root_size, uint64_t root_alignment) {
    if (capacity > PTRDIFF_MAX || root_size > capacity || root_alignment > SIZE_MAX)
        return NULL;
    size_t used = 0;
    cod_region_extent root;
    if (cod_region_layout_reserve(&used, (size_t)capacity, (size_t)root_size, 1,
                                  (size_t)root_alignment, &root) != COD_REGION_STORAGE_OK)
        return NULL;
    struct cod_exception_owner *owner = (struct cod_exception_owner *)malloc(sizeof(*owner));
    if (!owner)
        return NULL;
    owner->storage = (cod_region_storage){0};
    if (cod_region_storage_open(&owner->storage, (size_t)capacity) != COD_REGION_STORAGE_OK) {
        free(owner);
        return NULL;
    }
    owner->storage.used = used;
    owner->root = root;
    owner->identity_pins = 0;
    owner->retired = 0;
    owner->aggregate = 0;
    return owner;
}

void *cod_lang_exception_storage(void *handle) {
    struct cod_exception_owner *owner = (struct cod_exception_owner *)handle;
    return &owner->storage;
}

void cod_lang_pin_exception_identity(void *handle) {
    struct cod_exception_owner *owner = handle;
    if (owner) ++owner->identity_pins;
}

void cod_lang_unpin_exception_identity(void *handle) {
    struct cod_exception_owner *owner = handle;
    if (owner && --owner->identity_pins == 0 && owner->retired) free(owner);
}

static void *exception_root(void *handle) {
    struct cod_exception_owner *owner = (struct cod_exception_owner *)handle;
    return cod_region_storage_address(&owner->storage, owner->root);
}

static struct cod_retained_exception *deferred_members(struct cod_deferred_aggregate *aggregate) {
    return (struct cod_retained_exception *)(aggregate + 1);
}

void *cod_lang_acquire_deferred_aggregate(uint64_t members, uint64_t *failure_category) {
    const size_t header = sizeof(struct cod_deferred_aggregate);
    if (!cod_lang_deferred_extent_fits(members)) {
        *failure_category = COD_EXCEPTION_invalid_capacity;
        return NULL;
    }
    const size_t bytes = header + (size_t)members * sizeof(struct cod_retained_exception);
    const size_t capacity = bytes > COD_LANG_EXCEPTION_REGION_DEFAULT ? bytes : COD_LANG_EXCEPTION_REGION_DEFAULT;
#ifdef __cplusplus
    const size_t alignment = alignof(struct cod_deferred_aggregate);
#else
    const size_t alignment = _Alignof(struct cod_deferred_aggregate);
#endif
    struct cod_exception_owner *owner = (struct cod_exception_owner *)cod_lang_acquire_exception_region(
        capacity, bytes, alignment);
    if (!owner) {
        *failure_category = COD_EXCEPTION_out_of_memory;
        return NULL;
    }
    owner->aggregate = 1;
    struct cod_deferred_aggregate *aggregate = (struct cod_deferred_aggregate *)exception_root(owner);
    aggregate->retained = 0;
    aggregate->body.owner = NULL;
    aggregate->body.category = 0;
    *failure_category = 0;
    return owner;
}

void cod_lang_retain_deferred_failure_range(void *handle, uint64_t position, uint64_t category, uint64_t site,
                                            uint64_t requested, uint64_t available, uint64_t cause, void *owner,
                                            uint64_t object, uint64_t start, uint64_t step, uint64_t format) {
    // The emitter reserves the exact member array, writes it in order and
    // hands off each original region once. Position zero is the body field.
    struct cod_deferred_aggregate *aggregate = (struct cod_deferred_aggregate *)exception_root(handle);
    struct cod_retained_exception *entry = position ? deferred_members(aggregate) + aggregate->retained++ : &aggregate->body;
    struct cod_retained_exception value = {category, site, requested, available, cause, owner, object,
                                           start, step, format};
    *entry = value;
}

void cod_lang_retain_deferred_failure(void *handle, uint64_t position, uint64_t category, uint64_t site,
                                      uint64_t requested, uint64_t available, uint64_t cause, void *owner,
                                      uint64_t object) {
    cod_lang_retain_deferred_failure_range(handle, position, category, site, requested, available, cause,
                                          owner, object, 0, 0, 0);
}

static void schedule_exception_release(struct cod_exception_owner **pending, struct cod_exception_owner *owner) {
    if (owner) {
        owner->release_next = *pending;
        *pending = owner;
    }
}

void cod_lang_release_exception_region(void *handle) {
    struct cod_exception_owner *pending = NULL;
    schedule_exception_release(&pending, (struct cod_exception_owner *)handle);
    while (pending) {
        struct cod_exception_owner *owner = pending;
        pending = owner->release_next;
        if (owner->aggregate) {
            struct cod_deferred_aggregate *aggregate = (struct cod_deferred_aggregate *)exception_root(owner);
            for (size_t i = 0; i < aggregate->retained; ++i)
                schedule_exception_release(&pending, deferred_members(aggregate)[i].owner);
            schedule_exception_release(&pending, aggregate->body.owner);
        }
        cod_region_storage_release(&owner->storage);
        owner->retired = 1;
        if (owner->identity_pins == 0) free(owner);
    }
}

struct cod_native_text {
    const uint8_t *bytes;
    uint64_t size, extent;
};

struct cod_text {
    uint64_t size;
    uint8_t bytes[];
};

struct cod_lang_host_arguments {
    uint64_t count;
    struct cod_text *executable;
    struct cod_text *launch_dir;
    struct cod_text *launch_paths[COD_HOST_LAUNCH_FIELD_COUNT];
    struct cod_text *items[];
};

struct cod_lexical_allocation {
    struct cod_lexical_allocation *previous;
    void (*release)(void *);
};

struct cod_lexical_extent {
    struct cod_lexical_allocation allocation;
    cod_region_storage backing;
};

struct cod_lexical_text {
    struct cod_lexical_allocation allocation;
    _Alignas(struct cod_text) unsigned char text[];
};

struct cod_lexical_builder {
    struct cod_lexical_allocation allocation;
    uint8_t *bytes;
    size_t size, capacity;
};

static void publish_lexical_allocation(void **allocations, struct cod_lexical_allocation *allocation,
                                       void (*release)(void *)) {
    allocation->previous = *allocations;
    allocation->release = release;
    *allocations = allocation;
}

static void release_lexical_extent(void *allocation) {
    struct cod_lexical_extent *extent = allocation;
    cod_region_storage_release(&extent->backing);
    free(extent);
}

struct cod_host_region {
    cod_region_storage storage;
    size_t page_size;
    cod_lang_manager_selection current_manager;
};

#if defined(MAP_ANONYMOUS)
static size_t pages_for(size_t bytes, size_t page_size) {
    return bytes / page_size + (bytes % page_size != 0);
}

static cod_region_storage_status activate_region_pages(cod_region_storage *storage, size_t past) {
    const struct cod_host_region *region = (const struct cod_host_region *)storage;
    const size_t page_size = region->page_size;
    const size_t first = pages_for(storage->used, page_size);
    const size_t end = pages_for(past, page_size);
    if (first < end &&
        mprotect(storage->bytes + first * page_size, (end - first) * page_size, PROT_READ | PROT_WRITE))
        return COD_REGION_STORAGE_NO_MEMORY;
    return COD_REGION_STORAGE_OK;
}

static void close_host_region(cod_region_storage *storage) {
    munmap(storage->bytes, storage->capacity ? storage->capacity : 1);
}

#if defined(__linux__)
struct cod_growable_region {
    struct cod_host_region backing;
    size_t limit;
};

struct cod_file_region {
    struct cod_growable_region region;
    size_t file_extent;
    int file;
};

static size_t region_mapping_size(size_t required, size_t page_size) {
    const size_t pages = pages_for(required, page_size);
    return pages <= (size_t)PTRDIFF_MAX / page_size ? pages * page_size : 0;
}

static size_t hinted_region_mapping_size(uint64_t hint, size_t page_size) {
    const size_t largest = (size_t)PTRDIFF_MAX / page_size * page_size;
    if (hint >= largest) return largest;
    const size_t remainder = (size_t)hint % page_size;
    const size_t rounded_down = (size_t)hint - remainder;
    return remainder >= page_size - remainder ? rounded_down + page_size : rounded_down;
}

static cod_region_storage_status grow_region_pages(cod_region_storage *storage, size_t past) {
    if (past <= storage->capacity) return COD_REGION_STORAGE_OK;
    const struct cod_host_region *region = (const struct cod_host_region *)storage;
    const size_t page_size = region->page_size;
    const size_t required = region_mapping_size(past, page_size);
    if (!required) return COD_REGION_STORAGE_TOO_LARGE;

    void *base = mremap(storage->bytes, storage->capacity, required, MREMAP_MAYMOVE);
    if (base == MAP_FAILED) return COD_REGION_STORAGE_NO_MEMORY;
    storage->bytes = base;
    storage->capacity = required;
    return COD_REGION_STORAGE_OK;
}

static cod_region_storage_status file_region_error(int error) {
    return error == ENOSPC || error == EDQUOT ? COD_REGION_STORAGE_NO_SPACE : COD_REGION_STORAGE_IO;
}

static cod_region_storage_status reserve_file_pages(struct cod_file_region *builder, size_t past) {
    if (past <= builder->file_extent) return COD_REGION_STORAGE_OK;
    const size_t past_page = region_mapping_size(past, builder->region.backing.page_size);
    if (!past_page) return COD_REGION_STORAGE_TOO_LARGE;
    if (fallocate(builder->file, 0, (off_t)builder->file_extent,
                  (off_t)(past_page - builder->file_extent)))
        return file_region_error(errno);
    builder->file_extent = past_page;
    return COD_REGION_STORAGE_OK;
}

static cod_region_storage_status grow_file_region(cod_region_storage *storage, size_t past) {
    /* A failed remap can leave reserved blocks in the unnamed file. A
       retry reuses them; only a successful reserve advances storage->used. */
    const cod_region_storage_status status = reserve_file_pages((struct cod_file_region *)storage, past);
    if (status != COD_REGION_STORAGE_OK) return status;
    return grow_region_pages(storage, past);
}

static void close_file_region(cod_region_storage *storage) {
    struct cod_file_region *builder = (struct cod_file_region *)storage;
    if (storage->bytes) close_host_region(storage);
    if (builder->file >= 0) close(builder->file);
}

static uint64_t growable_region_result(cod_region_storage_status status) {
    switch (status) {
    case COD_REGION_STORAGE_OK: return 0;
    case COD_REGION_STORAGE_NO_MEMORY: return COD_RUNTIME_REGION_NO_BACKING;
    case COD_REGION_STORAGE_NO_SPACE: return COD_RUNTIME_REGION_NO_SPACE;
    case COD_REGION_STORAGE_IO: return COD_RUNTIME_REGION_IO;
    default: return COD_RUNTIME_REGION_INVALID;
    }
}

static uint64_t reserve_growable_region(cod_region_storage *storage, uint64_t bytes, uint64_t alignment) {
    if (bytes > PTRDIFF_MAX || alignment > _Alignof(max_align_t)) return COD_RUNTIME_REGION_INVALID;
    size_t used = storage->used;
    cod_region_extent extent;
    if (cod_region_layout_reserve(&used, (size_t)PTRDIFF_MAX, (size_t)bytes, 1,
                                  (size_t)alignment, &extent) != COD_REGION_STORAGE_OK)
        return COD_RUNTIME_REGION_INVALID;

    const struct cod_growable_region *region = (const struct cod_growable_region *)storage;
    if (used > region->limit) return COD_RUNTIME_REGION_FULL;

    const cod_region_storage_status status = storage->activate(storage, used);
    if (status != COD_REGION_STORAGE_OK) return growable_region_result(status);
    storage->used = used;
    return extent.offset;
}

static uint64_t open_dbmr_parent(const char *path, int *parent, const char **name) {
    if (!path || !*path) return COD_RUNTIME_REGION_INVALID;
    const char *slash = strrchr(path, '/');
    if (slash && !slash[1]) return COD_RUNTIME_REGION_INVALID;
    char *prefix = NULL;
    const char *directory = ".";
    if (slash == path) directory = "/";
    else if (slash) {
        prefix = strndup(path, (size_t)(slash - path));
        if (!prefix) return COD_RUNTIME_REGION_NO_BACKING;
        directory = prefix;
    }
    const int descriptor = open(directory, O_PATH | O_DIRECTORY | O_CLOEXEC);
    const int open_error = errno;
    free(prefix);
    if (descriptor < 0) return growable_region_result(file_region_error(open_error));
    *parent = descriptor;
    *name = slash ? slash + 1 : path;
    return 0;
}

static uint64_t acquire_file_region(const char *hint, uint64_t capacity_hint, size_t limit,
                                    size_t initial_extent, void **result) {
    const long host_page_size = sysconf(_SC_PAGESIZE);
    if (host_page_size <= 0 || (size_t)host_page_size % _Alignof(max_align_t) != 0)
        return COD_RUNTIME_REGION_NO_BACKING;
    const size_t page_size = (size_t)host_page_size;
    const size_t minimum = region_mapping_size(initial_extent, page_size);
    if (!minimum) return COD_RUNTIME_REGION_INVALID;

    const char *unused_name;
    int parent;
    const uint64_t parent_status = open_dbmr_parent(hint, &parent, &unused_name);
    if (parent_status) return parent_status;
    const int file = openat(parent, ".", O_TMPFILE | O_RDWR | O_CLOEXEC, 0666);
    const int stage_error = errno;
    close(parent);
    if (file < 0) return growable_region_result(file_region_error(stage_error));

    struct cod_file_region *builder = malloc(sizeof(*builder));
    if (!builder) {
        close(file);
        return COD_RUNTIME_REGION_NO_BACKING;
    }
    builder->file = file;
    builder->file_extent = 0;
    builder->region.backing.page_size = page_size;
    builder->region.limit = limit;
    const cod_region_storage_status prealloc = reserve_file_pages(builder, initial_extent);
    if (prealloc != COD_REGION_STORAGE_OK) {
        close(file);
        free(builder);
        return growable_region_result(prealloc);
    }
    size_t length = hinted_region_mapping_size(capacity_hint, page_size);
    if (length < minimum) length = minimum;
    void *base = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    if (base == MAP_FAILED && length > minimum) {
        length = minimum;
        base = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    }
    if (base == MAP_FAILED) {
        const int map_error = errno;
        close(file);
        free(builder);
        return map_error == ENOMEM ? COD_RUNTIME_REGION_NO_BACKING
            : growable_region_result(file_region_error(map_error));
    }
    builder->region.backing.storage = (cod_region_storage){
        base, length, 0, grow_file_region, close_file_region, 0, NULL
    };
    builder->region.backing.current_manager = (cod_lang_manager_selection){0};
    *result = &builder->region.backing.storage;
    return 0;
}
#endif
#endif

void *cod_lang_region_acquire(uint64_t capacity) {
    if (capacity > PTRDIFF_MAX) return NULL;
#if defined(MAP_ANONYMOUS)
    const long page_size = sysconf(_SC_PAGESIZE);
    if (page_size <= 0) return NULL;
    struct cod_host_region *region = malloc(sizeof(*region));
    if (!region) return NULL;
    void *bytes = mmap(NULL, capacity ? (size_t)capacity : 1, PROT_NONE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (bytes == MAP_FAILED) {
        free(region);
        return NULL;
    }
    region->storage = (cod_region_storage){bytes, (size_t)capacity, 0, activate_region_pages, close_host_region, 0, NULL};
    region->page_size = (size_t)page_size;
    region->current_manager = (cod_lang_manager_selection){0};
    return &region->storage;
#else
    struct cod_host_region *region = calloc(1, sizeof(*region));
    if (!region) return NULL;
    if (cod_region_storage_open(&region->storage, (size_t)capacity) == COD_REGION_STORAGE_OK)
        return &region->storage;
    free(region);
    return NULL;
#endif
}

uint64_t cod_lang_region_acquire_growable(uint64_t capacity_hint, uint64_t max_capacity,
                                          uint64_t initial_extent, void **result) {
    if (!result || initial_extent > PTRDIFF_MAX ||
        (max_capacity != COD_RUNTIME_REGION_NO_LIMIT && max_capacity > PTRDIFF_MAX))
        return COD_RUNTIME_REGION_INVALID;
#if defined(__linux__) && defined(MAP_ANONYMOUS)
    const long page_query = sysconf(_SC_PAGESIZE);
    if (page_query <= 0 || (size_t)page_query % _Alignof(max_align_t) != 0)
        return COD_RUNTIME_REGION_NO_BACKING;
    const size_t page_size = (size_t)page_query;
    const size_t minimum = region_mapping_size(initial_extent ? (size_t)initial_extent : 1, page_size);
    if (!minimum) return COD_RUNTIME_REGION_INVALID;
    if (initial_extent > max_capacity) return COD_RUNTIME_REGION_FULL;
    size_t length = hinted_region_mapping_size(capacity_hint, page_size);
    if (length < minimum) length = minimum;

    struct cod_growable_region *region = malloc(sizeof(*region));
    if (!region) return COD_RUNTIME_REGION_NO_BACKING;
    const int access = PROT_READ | PROT_WRITE;
    const int flags = MAP_PRIVATE | MAP_ANONYMOUS;
    void *base = mmap(NULL, length, access, flags, -1, 0);
    if (base == MAP_FAILED && length > minimum) {
        length = minimum;
        base = mmap(NULL, length, access, flags, -1, 0);
    }
    if (base == MAP_FAILED) {
        free(region);
        return COD_RUNTIME_REGION_NO_BACKING;
    }
#if defined(MADV_POPULATE_WRITE)
    const size_t prefault = capacity_hint < length ? (size_t)capacity_hint : length;
    if (prefault) (void)madvise(base, prefault, MADV_POPULATE_WRITE);
#endif
    region->backing.storage = (cod_region_storage){
        base, length, 0, grow_region_pages, close_host_region, 0, NULL
    };
    region->backing.page_size = page_size;
    region->backing.current_manager = (cod_lang_manager_selection){0};
    region->limit = max_capacity == COD_RUNTIME_REGION_NO_LIMIT ? (size_t)PTRDIFF_MAX : (size_t)max_capacity;
    *result = &region->backing.storage;
    return 0;
#else
    (void)capacity_hint;
    return COD_RUNTIME_REGION_NO_BACKING;
#endif
}

uint64_t cod_lang_region_acquire_workspace(uint64_t max_capacity, uint64_t initial_extent, void **result) {
    if (!result || max_capacity > PTRDIFF_MAX || initial_extent > PTRDIFF_MAX)
        return COD_RUNTIME_REGION_INVALID;
    if (initial_extent > max_capacity) return COD_RUNTIME_REGION_FULL;
    void *owner = cod_lang_region_acquire(max_capacity);
    if (!owner) return COD_RUNTIME_REGION_NO_BACKING;
    *result = owner;
    return 0;
}

struct cod_graph_header {
    unsigned char magic[7];
    uint8_t ptr_bits;
    uint64_t root_offset;
};
static const unsigned char cod_graph_magic[] = {'C', 'o', 'D', 'G', 'P', 'H', 1};

_Static_assert(sizeof(struct cod_graph_header) == 16, "graph prefix size");
_Static_assert(sizeof(cod_lang_lexical_span) <= COD_RUNTIME_LEXICAL_SPAN_WORDS * sizeof(uint64_t),
               "lexical span must fit the emitted anchor");

static size_t graph_backing_limit(uint64_t ptr_bits, uint64_t max_backing_size) {
    uint64_t limit = PTRDIFF_MAX;
    if (ptr_bits == 32 && limit > UINT64_C(0x100000000)) limit = UINT64_C(0x100000000);
    return (size_t)(max_backing_size < limit ? max_backing_size : limit);
}

static void write_graph_header(void *base, uint8_t ptr_bits, uint64_t root_offset) {
    struct cod_graph_header header = {.ptr_bits = ptr_bits, .root_offset = root_offset};
    memcpy(header.magic, cod_graph_magic, sizeof(cod_graph_magic));
    memcpy(base, &header, sizeof(header));
}

#if defined(__linux__)
static cod_region_storage_status grow_lexical_pages(cod_region_storage *storage, size_t required) {
    if (required <= storage->capacity) return COD_REGION_STORAGE_OK;
    cod_lang_lexical_span *span = (cod_lang_lexical_span *)storage;
    size_t page = span->page;
    if (!storage->bytes) {
        const long query = sysconf(_SC_PAGESIZE);
        if (query <= 0) return COD_REGION_STORAGE_NO_MEMORY;
        page = (size_t)query;
        if (page % _Alignof(max_align_t)) return COD_REGION_STORAGE_INVALID;
    }
    const size_t minimum = region_mapping_size(required, page);
    if (!minimum) return COD_REGION_STORAGE_FULL;
    size_t capacity = minimum;
    void *base;
    const uint8_t ptr_bits = storage->graph_ptr_bits ? storage->graph_ptr_bits : 32;
    if (storage->bytes) {
        const size_t limit = graph_backing_limit(ptr_bits, COD_RUNTIME_REGION_NO_LIMIT);
        const size_t whole_pages = limit / page * page;
        const size_t ceiling = minimum > whole_pages ? minimum : whole_pages;
        capacity = storage->capacity;
        while (capacity < minimum)
            capacity = capacity > ceiling / 2 ? ceiling : capacity * 2;
        base = mremap(storage->bytes, storage->capacity, capacity, MREMAP_MAYMOVE);
    } else {
        base = mmap(NULL, capacity, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    }
    if (base == MAP_FAILED) return COD_REGION_STORAGE_NO_MEMORY;
    if (!storage->bytes) write_graph_header(base, ptr_bits, 0);
    storage->bytes = base;
    storage->capacity = capacity;
    storage->graph_ptr_bits = ptr_bits;
    storage->activate = grow_lexical_pages;
    storage->close = close_host_region;
    span->page = page;
    return COD_REGION_STORAGE_OK;
}
#endif

struct cod_graph_layout {
    size_t limit;
    size_t initial_extent;
    size_t root_offset;
};

static uint64_t graph_region_layout(uint64_t max_backing_size, uint64_t ptr_bits, uint64_t root_bytes,
                                    uint64_t root_alignment, struct cod_graph_layout *result) {
    if ((ptr_bits != 32 && ptr_bits != 64) || root_bytes > PTRDIFF_MAX || root_alignment > SIZE_MAX)
        return COD_RUNTIME_REGION_INVALID;
    size_t initial_extent = sizeof(struct cod_graph_header);
    cod_region_extent root;
    const size_t bytes = root_bytes ? (size_t)root_bytes : 1;
    const cod_region_storage_status layout = cod_region_layout_reserve(
        &initial_extent, PTRDIFF_MAX, bytes, 1, (size_t)root_alignment, &root);
    if (layout != COD_REGION_STORAGE_OK) return COD_RUNTIME_REGION_INVALID;
    const size_t limit = graph_backing_limit(ptr_bits, max_backing_size);
    if (initial_extent > limit) return COD_RUNTIME_REGION_FULL;
    *result = (struct cod_graph_layout){limit, initial_extent, root.offset};
    return 0;
}

static uint64_t prepare_graph_region(void *owner, const struct cod_graph_layout *layout,
                                     uint8_t ptr_bits, void **result) {
    const uint64_t reserved = cod_lang_region_reserve(owner, layout->initial_extent, 1);
    if (reserved != 0) {
        cod_lang_region_release(owner);
        if (reserved == COD_RUNTIME_REGION_NO_BACKING || reserved == COD_RUNTIME_REGION_NO_SPACE ||
            reserved == COD_RUNTIME_REGION_IO) return reserved;
        return COD_RUNTIME_REGION_INVALID;
    }
    write_graph_header(cod_lang_region_address(owner, 0, sizeof(struct cod_graph_header)),
                       ptr_bits, layout->root_offset);
    ((cod_region_storage *)owner)->graph_ptr_bits = ptr_bits;
    *result = owner;
    return 0;
}

uint64_t cod_lang_graph_region_acquire(uint64_t capacity_hint, uint64_t max_backing_size,
                                      uint64_t ptr_bits, uint64_t root_bytes, uint64_t root_alignment,
                                      uint64_t workspace, void **result) {
    if (!result || workspace > 1) return COD_RUNTIME_REGION_INVALID;
    struct cod_graph_layout layout;
    const uint64_t layout_status = graph_region_layout(max_backing_size, ptr_bits, root_bytes, root_alignment, &layout);
    if (layout_status) return layout_status;
    void *owner;
    const uint64_t status = workspace
        ? cod_lang_region_acquire_workspace(layout.limit, layout.initial_extent, &owner)
        : cod_lang_region_acquire_growable(capacity_hint, layout.limit, layout.initial_extent, &owner);
    if (status) return status;
    return prepare_graph_region(owner, &layout, (uint8_t)ptr_bits, result);
}

uint64_t cod_lang_dbmr_region_acquire(const char *publish_hint, uint64_t capacity_hint,
                                     uint64_t max_backing_size, uint64_t ptr_bits,
                                     uint64_t root_bytes, uint64_t root_alignment, void **result) {
    if (!result) return COD_RUNTIME_REGION_INVALID;
    struct cod_graph_layout layout;
    const uint64_t layout_status = graph_region_layout(max_backing_size, ptr_bits, root_bytes, root_alignment, &layout);
    if (layout_status) return layout_status;
#if defined(__linux__) && defined(MAP_ANONYMOUS)
    void *owner;
    const uint64_t status = acquire_file_region(publish_hint, capacity_hint, layout.limit, layout.initial_extent, &owner);
    if (status) return status;
    return prepare_graph_region(owner, &layout, (uint8_t)ptr_bits, result);
#else
    (void)publish_hint;
    (void)capacity_hint;
    return COD_RUNTIME_REGION_IO;
#endif
}

#if defined(__linux__) && defined(MAP_ANONYMOUS)
/* V1 stores the unchanged graph, the canonical identity bytes, then this
   fixed trailer. Only the graph participates in owner-relative addressing. */
enum {
    dbmr_extent_word = 8,
    dbmr_identity_word = 16,
    dbmr_checksum_word = 24,
    dbmr_trailer_size = 32,
};
static const unsigned char dbmr_magic[] = {'C', 'o', 'D', 'D', 'B', 'M', 'R', 1};

_Static_assert(sizeof(off_t) >= sizeof(ptrdiff_t), "DBMR file offsets must cover the addressable image");

struct cod_dbmr_reader {
    cod_region_storage storage;
    size_t file_bytes;
};

static void close_dbmr_reader(cod_region_storage *storage) {
    const struct cod_dbmr_reader *reader = (const struct cod_dbmr_reader *)storage;
    munmap(storage->bytes, reader->file_bytes);
}

static void dbmr_write_word(unsigned char *bytes, uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) {
        bytes[i] = (unsigned char)value;
        value >>= 8;
    }
}

static uint64_t dbmr_read_word(const unsigned char *bytes) {
    uint64_t result = 0;
    for (unsigned i = 0; i < 8; ++i) result |= (uint64_t)bytes[i] << (8 * i);
    return result;
}

static uint64_t dbmr_checksum_bytes(uint64_t checksum, const unsigned char *bytes, size_t length) {
    for (size_t i = 0; i < length; ++i)
        checksum = (checksum ^ bytes[i]) * UINT64_C(1099511628211);
    return checksum;
}

static uint64_t dbmr_checksum(const unsigned char *graph, size_t extent, const void *identity,
                              size_t identity_bytes, const unsigned char *trailer) {
    uint64_t checksum = dbmr_checksum_bytes(UINT64_C(14695981039346656037), graph, extent);
    checksum = dbmr_checksum_bytes(checksum, identity, identity_bytes);
    return dbmr_checksum_bytes(checksum, trailer, dbmr_checksum_word);
}

static uint64_t dbmr_expected_layout(const cod_lang_dbmr_schema *schema, uint64_t ptr_bits,
                                     struct cod_graph_layout *layout) {
    if (!schema || !schema->identity || !schema->identity_bytes ||
        schema->identity_bytes > PTRDIFF_MAX - dbmr_trailer_size || !schema->validate)
        return COD_RUNTIME_REGION_INVALID;
    return graph_region_layout(COD_RUNTIME_REGION_NO_LIMIT, ptr_bits, schema->root_bytes,
                               schema->root_alignment, layout);
}

static uint64_t dbmr_check_graph(const unsigned char *graph, size_t extent, uint64_t ptr_bits,
                                 const struct cod_graph_layout *layout) {
    if (extent < sizeof(struct cod_graph_header) || memcmp(graph, cod_graph_magic, sizeof(cod_graph_magic)))
        return COD_RUNTIME_REGION_INVALID;
    if (graph[offsetof(struct cod_graph_header, ptr_bits)] != ptr_bits) return COD_RUNTIME_DBMR_WIDTH_MISMATCH;
    uint64_t root_offset;
    memcpy(&root_offset, graph + offsetof(struct cod_graph_header, root_offset), sizeof(root_offset));
    if (extent < layout->initial_extent || extent > layout->limit || root_offset != layout->root_offset)
        return COD_RUNTIME_REGION_INVALID;
    return 0;
}

static uint64_t write_dbmr_bytes(int file, const void *bytes, size_t length, size_t offset) {
    const unsigned char *cursor = bytes;
    while (length) {
        const ssize_t written = pwrite(file, cursor, length, (off_t)offset);
        if (written < 0 && errno == EINTR) continue;
        if (written < 0) return growable_region_result(file_region_error(errno));
        if (!written) return COD_RUNTIME_REGION_IO;
        cursor += (size_t)written;
        length -= (size_t)written;
        offset += (size_t)written;
    }
    return 0;
}

static uint64_t install_dbmr(int file, int parent, const char *name) {
    if (linkat(file, "", parent, name, AT_EMPTY_PATH) == 0) return 0;
    int error = errno;
    if (error == EPERM || error == ENOENT || error == EINVAL) {
        char descriptor[sizeof("/proc/self/fd/") + 3 * sizeof(file)];
        const int size = snprintf(descriptor, sizeof(descriptor), "/proc/self/fd/%d", file);
        if (size < 0 || (size_t)size >= sizeof(descriptor)) return COD_RUNTIME_REGION_IO;
        if (linkat(AT_FDCWD, descriptor, parent, name, AT_SYMLINK_FOLLOW) == 0) return 0;
        error = errno;
    }
    if (error == EEXIST) return COD_RUNTIME_DBMR_EXISTS;
    if (error == EXDEV) return COD_RUNTIME_DBMR_CROSS_FILESYSTEM;
    return growable_region_result(file_region_error(error));
}

static uint64_t publish_dbmr(cod_region_storage *storage, const char *filename,
                             const cod_lang_dbmr_schema *schema) {
    if (storage->activate != grow_file_region && storage->activate != grow_region_pages &&
        storage->activate != activate_region_pages) return COD_RUNTIME_REGION_INVALID;
    const uint64_t width = storage->graph_ptr_bits;
    struct cod_graph_layout layout;
    uint64_t status = dbmr_expected_layout(schema, width, &layout);
    if (status) return status;
    const size_t extent = storage->used;
    const size_t identity_bytes = (size_t)schema->identity_bytes;
    if (extent > (size_t)PTRDIFF_MAX - dbmr_trailer_size - identity_bytes) return COD_RUNTIME_REGION_INVALID;
    status = dbmr_check_graph(storage->bytes, extent, width, &layout);
    if (status) return status;
    status = schema->validate(storage->bytes, extent, layout.root_offset, width);
    if (status) return status;

    const char *name;
    int parent;
    status = open_dbmr_parent(filename, &parent, &name);
    if (status) return status;
    /* The selected filename can borrow text from the consumed graph. */
    char *destination = strdup(name);
    if (!destination) {
        close(parent);
        return COD_RUNTIME_REGION_NO_BACKING;
    }
    unsigned char trailer[dbmr_trailer_size];
    memcpy(trailer, dbmr_magic, sizeof(dbmr_magic));
    dbmr_write_word(trailer + dbmr_extent_word, extent);
    dbmr_write_word(trailer + dbmr_identity_word, identity_bytes);
    dbmr_write_word(trailer + dbmr_checksum_word,
                    dbmr_checksum(storage->bytes, extent, schema->identity, identity_bytes, trailer));

    int file = -1;
    if (storage->activate == grow_file_region) {
        if (munmap(storage->bytes, storage->capacity) != 0) {
            status = growable_region_result(file_region_error(errno));
        } else {
            struct cod_file_region *builder = (struct cod_file_region *)storage;
            storage->bytes = NULL;
            file = builder->file;
            builder->file = -1;
        }
    } else {
        file = openat(parent, ".", O_TMPFILE | O_RDWR | O_CLOEXEC, 0666);
        status = file < 0 ? growable_region_result(file_region_error(errno))
                          : write_dbmr_bytes(file, storage->bytes, extent, 0);
    }
    if (!status) status = write_dbmr_bytes(file, schema->identity, identity_bytes, extent);
    if (!status) status = write_dbmr_bytes(file, trailer, sizeof(trailer), extent + identity_bytes);
    if (!status && ftruncate(file, (off_t)(extent + identity_bytes + sizeof(trailer))) != 0)
        status = growable_region_result(file_region_error(errno));
    /* Linux fsync flushes dirty shared-mapping pages as well as the trailer. */
    if (!status && fsync(file) != 0) status = growable_region_result(file_region_error(errno));
    if (!status) status = install_dbmr(file, parent, destination);
    if (file >= 0) close(file);
    close(parent);
    free(destination);
    return status;
}

static uint64_t read_dbmr(const char *filename, uint64_t ptr_bits, const cod_lang_dbmr_schema *schema,
                          const struct cod_graph_layout *layout, void **result) {
    const int file = open(filename, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (file < 0) return growable_region_result(file_region_error(errno));
    struct stat info;
    uint64_t status = 0;
    unsigned char *graph = MAP_FAILED;
    size_t file_bytes = 0;
    const size_t identity_bytes = (size_t)schema->identity_bytes;
    if (fstat(file, &info) != 0) {
        status = growable_region_result(file_region_error(errno));
    } else if (!S_ISREG(info.st_mode) || info.st_nlink == 0 || info.st_size < 0 ||
               (uintmax_t)info.st_size > PTRDIFF_MAX ||
               (uintmax_t)info.st_size < dbmr_trailer_size + identity_bytes + sizeof(struct cod_graph_header)) {
        status = COD_RUNTIME_REGION_INVALID;
    } else {
        file_bytes = (size_t)info.st_size;
        graph = mmap(NULL, file_bytes, PROT_READ, MAP_SHARED, file, 0);
        if (graph == MAP_FAILED)
            status = errno == ENOMEM ? COD_RUNTIME_REGION_NO_BACKING : growable_region_result(file_region_error(errno));
    }
    close(file);
    if (status) return status;

    const unsigned char *trailer = graph + file_bytes - dbmr_trailer_size;
    const size_t extent = file_bytes - dbmr_trailer_size - identity_bytes;
    status = dbmr_check_graph(graph, extent, ptr_bits, layout);
    if (!status && (memcmp(trailer, dbmr_magic, sizeof(dbmr_magic)) ||
                    dbmr_read_word(trailer + dbmr_extent_word) != extent ||
                    dbmr_read_word(trailer + dbmr_identity_word) != identity_bytes ||
                    memcmp(graph + extent, schema->identity, identity_bytes) ||
                    dbmr_read_word(trailer + dbmr_checksum_word) !=
                        dbmr_checksum(graph, extent, graph + extent, identity_bytes, trailer)))
        status = COD_RUNTIME_REGION_INVALID;
    if (!status) status = schema->validate(graph, extent, layout->root_offset, ptr_bits);
    if (!status) {
        struct cod_dbmr_reader *reader = malloc(sizeof(*reader));
        if (reader) {
            reader->storage = (cod_region_storage){graph, extent, extent, NULL, close_dbmr_reader, (uint8_t)ptr_bits, NULL};
            reader->file_bytes = file_bytes;
            *result = &reader->storage;
            return 0;
        }
        status = COD_RUNTIME_REGION_NO_BACKING;
    }
    munmap(graph, file_bytes);
    return status;
}
#endif

struct cod_dbmr_visit_entry {
    uint64_t offset, interpretation;
    cod_lang_dbmr_visit visit;
};

struct cod_lang_dbmr_walk {
    const unsigned char *graph;
    uint64_t extent, first;
    struct cod_dbmr_visit_entry *entries;
    size_t used, capacity;
    size_t *table;
    size_t table_size;
};

static size_t dbmr_visit_bucket(const cod_lang_dbmr_walk *walk, uint64_t offset, uint64_t interpretation) {
    uint64_t hash = offset + UINT64_C(0x9e3779b97f4a7c15) * interpretation;
    hash ^= hash >> 30;
    hash *= UINT64_C(0xbf58476d1ce4e5b9);
    hash ^= hash >> 27;
    hash *= UINT64_C(0x94d049bb133111eb);
    size_t at = (size_t)(hash ^ (hash >> 31)) & (walk->table_size - 1);
    while (walk->table[at]) {
        const struct cod_dbmr_visit_entry *entry = &walk->entries[walk->table[at] - 1];
        if (entry->offset == offset && entry->interpretation == interpretation) break;
        at = (at + 1) & (walk->table_size - 1);
    }
    return at;
}

static bool dbmr_grow_walk(cod_lang_dbmr_walk *walk) {
    if (walk->capacity > PTRDIFF_MAX / sizeof(*walk->entries) / 2 ||
        walk->table_size > PTRDIFF_MAX / sizeof(*walk->table) / 2) return false;
    const size_t capacity = walk->capacity ? walk->capacity * 2 : 16;
    const size_t table_size = capacity * 2;
    size_t *table = calloc(table_size, sizeof(*table));
    if (!table) return false;
    struct cod_dbmr_visit_entry *entries = realloc(walk->entries, capacity * sizeof(*entries));
    if (!entries) {
        free(table);
        return false;
    }
    free(walk->table);
    walk->entries = entries;
    walk->table = table;
    walk->capacity = capacity;
    walk->table_size = table_size;
    for (size_t i = 0; i < walk->used; ++i) {
        const size_t at = dbmr_visit_bucket(walk, entries[i].offset, entries[i].interpretation);
        table[at] = i + 1;
    }
    return true;
}

uint64_t cod_lang_dbmr_check_target(cod_lang_dbmr_walk *walk, uint64_t offset, uint64_t bytes,
                                   uint64_t alignment, uint64_t interpretation, cod_lang_dbmr_visit visit) {
    if (!alignment || (alignment & (alignment - 1)) || offset % alignment ||
        offset < walk->first || offset > walk->extent || bytes > walk->extent - offset)
        return COD_RUNTIME_REGION_INVALID;
    if (!visit) return 0;
    if (walk->table_size && walk->table[dbmr_visit_bucket(walk, offset, interpretation)]) return 0;
    if (walk->used == walk->capacity && !dbmr_grow_walk(walk)) return COD_RUNTIME_REGION_NO_BACKING;
    const size_t at = dbmr_visit_bucket(walk, offset, interpretation);
    walk->entries[walk->used++] = (struct cod_dbmr_visit_entry){offset, interpretation, visit};
    walk->table[at] = walk->used;
    return 0;
}

uint64_t cod_lang_dbmr_check_graph(const unsigned char *graph, uint64_t extent, uint64_t root_offset,
                                  uint64_t root_bytes, uint64_t root_alignment, cod_lang_dbmr_visit root) {
    if (!graph || !root_offset || extent > PTRDIFF_MAX) return COD_RUNTIME_REGION_INVALID;
    cod_lang_dbmr_walk walk = {.graph = graph, .extent = extent, .first = root_offset};
    uint64_t status = cod_lang_dbmr_check_target(&walk, root_offset, root_bytes, root_alignment, 0, root);
    for (size_t i = 0; !status && i < walk.used; ++i) {
        const struct cod_dbmr_visit_entry entry = walk.entries[i];
        status = entry.visit(&walk, walk.graph + entry.offset, entry.offset);
    }
    free(walk.table);
    free(walk.entries);
    return status;
}

uint64_t cod_lang_dbmr_publish(void *owner, const char *filename, const cod_lang_dbmr_schema *schema) {
    if (!owner) return COD_RUNTIME_REGION_INVALID;
#if defined(__linux__) && defined(MAP_ANONYMOUS)
    const uint64_t status = publish_dbmr(owner, filename, schema);
#else
    (void)filename;
    (void)schema;
    const uint64_t status = COD_RUNTIME_REGION_IO;
#endif
    cod_lang_region_release(owner);
    return status;
}

uint64_t cod_lang_dbmr_open(const char *filename, uint64_t ptr_bits, const cod_lang_dbmr_schema *schema,
                            void **result) {
    if (!filename || !*filename || !result) return COD_RUNTIME_REGION_INVALID;
#if defined(__linux__) && defined(MAP_ANONYMOUS)
    struct cod_graph_layout layout;
    const uint64_t status = dbmr_expected_layout(schema, ptr_bits, &layout);
    return status ? status : read_dbmr(filename, ptr_bits, schema, &layout, result);
#else
    (void)ptr_bits;
    (void)schema;
    return COD_RUNTIME_REGION_IO;
#endif
}

uint64_t cod_lang_graph_region_ptr_bits(const void *owner) {
    const cod_region_storage *storage = owner;
    return storage->graph_ptr_bits;
}

uint64_t cod_lang_graph_region_kind(const void *owner) {
    const cod_region_storage *storage = owner;
    if (!storage || !storage->graph_ptr_bits) return COD_RUNTIME_REGION_UNKNOWN;
#if defined(__linux__) && defined(MAP_ANONYMOUS)
    if (storage->close == close_dbmr_reader) return COD_RUNTIME_REGION_DBMR_READER;
    if (storage->close == close_file_region) return COD_RUNTIME_REGION_DBMR_BUILDER;
    if (storage->activate == grow_lexical_pages) return COD_RUNTIME_REGION_UNKNOWN;
#endif
#if defined(MAP_ANONYMOUS)
    if (storage->close == close_host_region) return COD_RUNTIME_REGION_RAM;
#endif
    return COD_RUNTIME_REGION_UNKNOWN;
}

uint64_t cod_lang_graph_region_root_offset(const void *owner) {
    const cod_region_storage *storage = owner;
    uint64_t offset;
    memcpy(&offset, storage->bytes + offsetof(struct cod_graph_header, root_offset), sizeof(offset));
    return offset;
}

uint64_t cod_lang_region_reserve(void *owner, uint64_t bytes, uint64_t alignment) {
    if (!owner) return COD_RUNTIME_REGION_FULL;
#if defined(__linux__) && defined(MAP_ANONYMOUS)
    cod_region_storage *storage = owner;
    if (storage->activate == grow_region_pages || storage->activate == grow_file_region)
        return reserve_growable_region(storage, bytes, alignment);
    if (storage->close == close_dbmr_reader) return COD_RUNTIME_REGION_INVALID;
    if (storage->activate == grow_lexical_pages) {
        const uint64_t offset = cod_lang_lexical_span_reserve((cod_lang_lexical_span *)storage, bytes, alignment);
        return offset == COD_RUNTIME_REGION_FULL ? COD_RUNTIME_REGION_NO_BACKING : offset;
    }
#endif
    if (bytes > PTRDIFF_MAX || alignment > _Alignof(max_align_t)) return COD_RUNTIME_REGION_FULL;
    cod_region_extent extent;
    switch (cod_region_storage_reserve(owner, (size_t)bytes, 1, (size_t)alignment, &extent)) {
    case COD_REGION_STORAGE_OK: return extent.offset;
    case COD_REGION_STORAGE_NO_MEMORY: return COD_RUNTIME_REGION_NO_BACKING;
    default: return COD_RUNTIME_REGION_FULL;
    }
}

uint64_t cod_lang_region_singleton(void *owner, uint64_t module, uint64_t declaration) {
    cod_region_storage *storage = owner;
    if (!storage) return COD_RUNTIME_REGION_FULL;
    for (cod_singleton_extent *cell = storage->singletons; cell; cell = cell->next)
        if (cell->module == module && cell->declaration == declaration) return cell->offset;

    cod_singleton_extent *cell = malloc(sizeof(*cell));
    if (!cell) return COD_RUNTIME_REGION_NO_BACKING;
    /* An unmaterialized lexical controller is the only live owner with no
       backing. Its first reservation also establishes the graph prefix. */
    const uint64_t offset = storage->bytes ? cod_lang_region_reserve(owner, 1, 1)
                                          : cod_lang_lexical_span_reserve(owner, 1, 1);
    if (offset > PTRDIFF_MAX) {
        free(cell);
        return offset;
    }
    *cell = (cod_singleton_extent){storage->singletons, module, declaration, offset};
    storage->singletons = cell;
    return offset;
}

static void *resolve_region_storage(const cod_region_storage *owner, uint64_t offset, uint64_t bytes) {
    if (!owner || offset > PTRDIFF_MAX || bytes > PTRDIFF_MAX) return NULL;
    return cod_region_storage_address(owner, (cod_region_extent){(size_t)offset, (size_t)bytes});
}

void *cod_lang_region_address(void *owner, uint64_t offset, uint64_t bytes) {
    return resolve_region_storage(owner, offset, bytes);
}

const cod_lang_manager_selection *cod_lang_region_current_manager(void *owner) {
    const cod_region_storage *storage = owner;
    if (!storage || !storage->graph_ptr_bits) return NULL;
#if defined(MAP_ANONYMOUS)
    if (storage->activate != activate_region_pages
#if defined(__linux__)
        && storage->activate != grow_region_pages && storage->activate != grow_file_region
#endif
    ) return NULL;
#endif
    const cod_lang_manager_selection *selection = &((struct cod_host_region *)owner)->current_manager;
    return selection->discriminator ? selection : NULL;
}

void cod_lang_region_install_manager(void *owner, cod_lang_manager_selection *saved,
                                     uint64_t locator, uint64_t discriminator) {
    struct cod_host_region *region = owner;
    *saved = region->current_manager;
    region->current_manager = (cod_lang_manager_selection){locator, discriminator};
}

void cod_lang_region_restore_manager(void *owner, const cod_lang_manager_selection *saved) {
    ((struct cod_host_region *)owner)->current_manager = *saved;
}

uint64_t cod_lang_region_remaining(const void *owner) {
    const cod_region_storage *storage = owner;
    size_t capacity = storage->capacity;
#if defined(__linux__) && defined(MAP_ANONYMOUS)
    if (storage->activate == grow_region_pages || storage->activate == grow_file_region) {
        const struct cod_growable_region *region = (const struct cod_growable_region *)storage;
        if (region->limit < capacity) capacity = region->limit;
    }
#endif
    return capacity - storage->used;
}

void cod_lang_region_release(void *owner) {
    if (!owner) return;
    cod_region_storage_release(owner);
    free(owner);
}

void *cod_lang_lexical_extent_allocate(void **allocations, uint64_t bytes, uint64_t alignment) {
    if (!allocations || bytes > SIZE_MAX || bytes > PTRDIFF_MAX || !alignment ||
        alignment > _Alignof(max_align_t) || (alignment & (alignment - 1)))
        return NULL;

    struct cod_lexical_extent *extent = malloc(sizeof(*extent));
    if (!extent) return NULL;
    extent->backing = (cod_region_storage){0};
    if (cod_region_storage_open_layout(&extent->backing, (size_t)bytes) != COD_REGION_STORAGE_OK) {
        free(extent);
        return NULL;
    }
    publish_lexical_allocation(allocations, &extent->allocation, release_lexical_extent);
    return extent->backing.bytes;
}

uint64_t cod_lang_lexical_span_reserve(cod_lang_lexical_span *span, uint64_t bytes, uint64_t alignment) {
#if defined(__linux__)
    if (!span || !bytes || bytes > PTRDIFF_MAX || alignment > SIZE_MAX)
        return COD_RUNTIME_REGION_FULL;
    cod_region_storage *storage = &span->storage;
    const uint8_t ptr_bits = storage->graph_ptr_bits ? storage->graph_ptr_bits : 32;
    const size_t limit = graph_backing_limit(ptr_bits, COD_RUNTIME_REGION_NO_LIMIT);
    size_t required = storage->bytes ? storage->used : sizeof(struct cod_graph_header);
    cod_region_extent extent;
    if (cod_region_layout_reserve(&required, limit, 1, (size_t)bytes,
                                  (size_t)alignment, &extent) != COD_REGION_STORAGE_OK)
        return COD_RUNTIME_REGION_FULL;

    switch (grow_lexical_pages(storage, required)) {
    case COD_REGION_STORAGE_OK:
        storage->used = required;
        return extent.offset;
    case COD_REGION_STORAGE_NO_MEMORY: return COD_RUNTIME_REGION_NO_BACKING;
    default: return COD_RUNTIME_REGION_FULL;
    }
#else
    (void)span;
    (void)bytes;
    (void)alignment;
    return COD_RUNTIME_REGION_NO_BACKING;
#endif
}

void *cod_lang_lexical_span_address(const cod_lang_lexical_span *span, uint64_t offset, uint64_t bytes) {
    return span ? resolve_region_storage(&span->storage, offset, bytes) : NULL;
}

void cod_lang_lexical_span_release(cod_lang_lexical_span *span) {
    if (span && span->storage.bytes) {
        cod_region_storage_release(&span->storage);
        span->page = 0;
    }
}

static void initialize_text(struct cod_text *text, const uint8_t *bytes, uint64_t size) {
    text->size = size;
    if (size) memcpy(text->bytes, bytes, (size_t)size);
    text->bytes[size] = 0;
}

static struct cod_text *copy_text(const uint8_t *bytes, size_t size) {
    if (size > PTRDIFF_MAX - sizeof(struct cod_text) - 1) return NULL;
    struct cod_text *text = malloc(sizeof(*text) + size + 1);
    if (text) initialize_text(text, bytes, size);
    return text;
}

static struct cod_text *lexical_text(void **allocations, const uint8_t *bytes, uint64_t size) {
    if (size > PTRDIFF_MAX - sizeof(struct cod_lexical_text) - sizeof(struct cod_text) - 1) return NULL;
    struct cod_lexical_text *object = malloc(sizeof(*object) + sizeof(struct cod_text) + (size_t)size + 1);
    if (!object) return NULL;
    struct cod_text *text = (void *)object->text;
    initialize_text(text, bytes, size);
    publish_lexical_allocation(allocations, &object->allocation, free);
    return text;
}

void *cod_lang_lexical_text_create(void **allocations, const void *input) {
    const struct cod_text *source = input;
    return lexical_text(allocations, source->bytes, source->size);
}

static uint64_t reserve_region_text(void *owner, uint64_t size) {
    if (size > PTRDIFF_MAX - sizeof(struct cod_text) - 1) return COD_RUNTIME_REGION_INVALID;
    return cod_lang_region_reserve(owner, sizeof(struct cod_text) + size + 1, _Alignof(struct cod_text));
}

uint64_t cod_lang_region_text_create(void *owner, const void *input, const void *source_owner, void **result) {
    *result = NULL;
    const struct cod_text *source = input;
    const uint64_t size = source->size;
    const bool same_owner = owner == source_owner;
    uint64_t source_offset = 0;
    if (same_owner)
        source_offset = (uintptr_t)source - (uintptr_t)cod_lang_region_address(owner, 0, 0);
    const uint64_t offset = reserve_region_text(owner, size);
    if (offset >= COD_RUNTIME_REGION_IO) return offset;
    const uint64_t extent = sizeof(*source) + size + 1;
    if (same_owner) source = cod_lang_region_address(owner, source_offset, extent);
    struct cod_text *text = cod_lang_region_address(owner, offset, extent);
    initialize_text(text, source->bytes, size);
    *result = text;
    return 0;
}

void *cod_lang_native_text_snapshot(const void *input, int c_string) {
    const struct cod_native_text *source = input;
    if (!source || !source->bytes || source->size > source->extent || source->extent > PTRDIFF_MAX ||
        source->size > PTRDIFF_MAX - sizeof(struct cod_text) - 1)
        return NULL;
    const size_t size = (size_t)source->size;
    if (c_string && (source->extent == size || source->bytes[size] != 0)) return NULL;
    struct cod_text *text = copy_text(source->bytes, size);
    if (!text) return NULL;
    if (!cod_utf8_valid(text->bytes, size) || (c_string && memchr(text->bytes, 0, size))) {
        free(text);
        return NULL;
    }
    return text;
}

static void discard_host_arguments(cod_lang_host_arguments *arguments) {
    if (!arguments) return;
    for (uint64_t index = 0; index < arguments->count; ++index)
        free(arguments->items[index]);
    free(arguments->executable);
    free(arguments->launch_dir);
    for (unsigned field = 0; field < COD_HOST_LAUNCH_FIELD_COUNT; ++field)
        free(arguments->launch_paths[field]);
    free(arguments);
}

void cod_lang_host_arguments_release(cod_lang_host_arguments *arguments) {
    discard_host_arguments(arguments);
}

int cod_lang_host_arguments_snapshot(int argc, char *const *argv,
                                     cod_lang_host_arguments **result, uint64_t *bad_index) {
    if (argc < 0 || (argc && !argv)) {
        *bad_index = UINT64_MAX;
        return COD_HOST_ARGUMENTS_INVALID;
    }

    const uint64_t count = (uint64_t)argc;
    if (count > (PTRDIFF_MAX - sizeof(cod_lang_host_arguments)) / sizeof(struct cod_text *))
        return COD_HOST_ARGUMENTS_OUT_OF_MEMORY;
    cod_lang_host_arguments *arguments =
        malloc(sizeof(*arguments) + (size_t)count * sizeof(*arguments->items));
    if (!arguments) return COD_HOST_ARGUMENTS_OUT_OF_MEMORY;
    *arguments = (cod_lang_host_arguments){0};

    for (uint64_t index = 0; index < count; ++index) {
        const char *argument = argv[index];
        const size_t size = argument ? strlen(argument) : 0;
        if (!argument || !cod_utf8_valid((const uint8_t *)argument, size)) {
            discard_host_arguments(arguments);
            *bad_index = index;
            return COD_HOST_ARGUMENTS_INVALID;
        }
        struct cod_text *text = copy_text((const uint8_t *)argument, size);
        if (!text) {
            discard_host_arguments(arguments);
            return COD_HOST_ARGUMENTS_OUT_OF_MEMORY;
        }
        arguments->items[index] = text;
        arguments->count++;
    }
    *result = arguments;
    return COD_HOST_ARGUMENTS_READY;
}

uint64_t cod_lang_host_arguments_count(const cod_lang_host_arguments *arguments) {
    return arguments->count;
}

const void *cod_lang_host_arguments_at(const cod_lang_host_arguments *arguments, uint64_t index) {
    return index < arguments->count ? arguments->items[index] : NULL;
}

char *cod_lang_host_executable_path(void) {
#if defined(__linux__)
    size_t capacity = 256;
    char *path = NULL;
    for (;;) {
        char *grown = realloc(path, capacity);
        if (!grown) {
            free(path);
            errno = ENOMEM;
            return NULL;
        }
        path = grown;
        const ssize_t size = readlink("/proc/self/exe", path, capacity);
        if (size < 0 || (size_t)size < capacity) {
            if (size > 0 && path[0] == '/') {
                path[size] = 0;
                return path;
            }
            const int error = size < 0 ? errno : EINVAL;
            free(path);
            errno = error;
            return NULL;
        }
        if (capacity > (size_t)PTRDIFF_MAX / 2) {
            free(path);
            errno = ENOMEM;
            return NULL;
        }
        capacity *= 2;
    }
#else
    errno = ENOSYS;
    return NULL;
#endif
}

static char *host_working_directory(void) {
#if defined(__unix__) || defined(__APPLE__)
    return getcwd(NULL, 0);
#else
    errno = ENOSYS;
    return NULL;
#endif
}

static int host_path_payload(unsigned path, struct cod_text **result) {
    char *bytes = path == COD_HOST_EXECUTABLE ? cod_lang_host_executable_path() : host_working_directory();
    if (!bytes) {
        if (errno == ENOMEM) return COD_HOST_PATHS_OUT_OF_MEMORY;
        return path == COD_HOST_EXECUTABLE ? COD_HOST_EXECUTABLE_UNAVAILABLE : COD_HOST_LAUNCH_DIR_UNAVAILABLE;
    }
    *result = copy_text((const uint8_t *)bytes, strlen(bytes));
    free(bytes);
    return *result ? COD_HOST_PATHS_READY : COD_HOST_PATHS_OUT_OF_MEMORY;
}

int cod_lang_host_paths_prepare(unsigned requested, cod_lang_host_arguments **owner) {
    struct cod_text *executable = NULL, *launch_dir = NULL;
    int status = COD_HOST_PATHS_READY;
    if (requested & COD_HOST_EXECUTABLE)
        status = host_path_payload(COD_HOST_EXECUTABLE, &executable);
    if (status == COD_HOST_PATHS_READY && (requested & COD_HOST_LAUNCH_DIR))
        status = host_path_payload(COD_HOST_LAUNCH_DIR, &launch_dir);
    cod_lang_host_arguments *prepared = *owner;
    if (status == COD_HOST_PATHS_READY && !prepared) {
        prepared = malloc(sizeof(*prepared));
        if (prepared) *prepared = (cod_lang_host_arguments){0};
        else status = COD_HOST_PATHS_OUT_OF_MEMORY;
    }
    if (status != COD_HOST_PATHS_READY) {
        free(executable);
        free(launch_dir);
        return status;
    }
    prepared->executable = executable;
    prepared->launch_dir = launch_dir;
    *owner = prepared;
    return COD_HOST_PATHS_READY;
}

const void *cod_lang_host_path(const cod_lang_host_arguments *owner, unsigned path) {
    if (!owner) return NULL;
    if (path == COD_HOST_EXECUTABLE) return owner->executable;
    if (path == COD_HOST_LAUNCH_DIR) return owner->launch_dir;
    for (unsigned field = 0; field < COD_HOST_LAUNCH_FIELD_COUNT; ++field)
        if (path == cod_host_launch_selector(field)) return owner->launch_paths[field];
    return NULL;
}

#if defined(__linux__)
static uint64_t launch_locator_word(const char *bytes, size_t length) {
    uint64_t value = 0;
    for (size_t i = 0; i < length; ++i) {
        const unsigned char digit = (unsigned char)bytes[i];
        if (digit >= '0' && digit <= '9') value = (value << 4) | (unsigned)(digit - '0');
        else if (digit >= 'a' && digit <= 'f') value = (value << 4) | (unsigned)(digit - 'a' + 10);
        else return UINT64_MAX;
    }
    return value;
}

static int claim_launch_locator(void) {
    const char *locator = getenv(COD_HOST_LAUNCH_LOCATOR);
    if (!locator || strlen(locator) != COD_HOST_LAUNCH_LOCATOR_SIZE ||
        locator[8] != ':' || locator[25] != ':' || locator[42] != ':') return -1;
    const uint64_t descriptor = launch_locator_word(locator, 8);
    const uint64_t device = launch_locator_word(locator + 9, 16);
    const uint64_t inode = launch_locator_word(locator + 26, 16);
    const uint64_t child = launch_locator_word(locator + 43, COD_HOST_LAUNCH_PID_DIGITS);
    if (descriptor < 3 || descriptor > INT_MAX || child != (uint64_t)getpid() ||
        device == UINT64_MAX || inode == UINT64_MAX) return -1;
    const int fd = (int)descriptor;
    struct stat info;
    if (fstat(fd, &info) || !S_ISREG(info.st_mode) ||
        (uint64_t)info.st_dev != device || (uint64_t)info.st_ino != inode) return -1;
    const int seals = fcntl(fd, F_GET_SEALS);
    if (seals < 0 || (seals & COD_HOST_LAUNCH_SEALS) != COD_HOST_LAUNCH_SEALS) return -1;
    if (unsetenv(COD_HOST_LAUNCH_LOCATOR) || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0) {
        close(fd);
        return -2;
    }
    return fd;
}

static bool read_launch_bytes(int fd, void *bytes, size_t size, off_t offset) {
    uint8_t *cursor = bytes;
    while (size) {
        const ssize_t received = pread(fd, cursor, size, offset);
        if (received < 0 && errno == EINTR) continue;
        if (received <= 0) return false;
        cursor += received;
        size -= (size_t)received;
        offset += received;
    }
    return true;
}

static int read_launch_path(int fd, uint64_t size, off_t offset, struct cod_text **result) {
    if (!size) return COD_HOST_LAUNCH_READY;
    if (size > PTRDIFF_MAX - sizeof(struct cod_text) - 1) return COD_HOST_LAUNCH_INVALID;
    struct cod_text *text = malloc(sizeof(*text) + (size_t)size + 1);
    if (!text) return COD_HOST_LAUNCH_OUT_OF_MEMORY;
    if (!read_launch_bytes(fd, text->bytes, (size_t)size, offset) || text->bytes[0] != '/' ||
        memchr(text->bytes, 0, (size_t)size) || !cod_utf8_valid(text->bytes, size)) {
        free(text);
        return COD_HOST_LAUNCH_INVALID;
    }
    text->size = size;
    text->bytes[size] = 0;
    *result = text;
    return COD_HOST_LAUNCH_READY;
}
#endif

int cod_lang_host_launch_claim(void) {
#if defined(__linux__)
    return claim_launch_locator();
#else
    return -1;
#endif
}

void cod_lang_host_launch_close(int descriptor) {
#if defined(__linux__)
    if (descriptor >= 0) close(descriptor);
#else
    (void)descriptor;
#endif
}

int cod_lang_host_launch_prepare(int descriptor, unsigned paths, cod_lang_host_arguments **owner) {
    if (descriptor == -1) return COD_HOST_LAUNCH_READY;
#if defined(__linux__)
    cod_host_launch_record record;
    struct stat info;
    if (descriptor < 0 || fstat(descriptor, &info) || info.st_size < (off_t)sizeof(record) ||
        !read_launch_bytes(descriptor, &record, sizeof(record), 0) ||
        record.signature != COD_HOST_LAUNCH_SIGNATURE || record.paths != paths ||
        !paths || (paths & ~COD_HOST_LAUNCH_METADATA))
        return COD_HOST_LAUNCH_INVALID;
    const uint64_t bytes = (uint64_t)info.st_size - sizeof(record);
    uint64_t remaining = bytes;
    for (unsigned field = 0; field < COD_HOST_LAUNCH_FIELD_COUNT; ++field) {
        const bool requested = (paths & cod_host_launch_selector(field)) != 0;
        const uint64_t size = record.sizes[field];
        if (size > remaining || (size && !requested) ||
            (!size && requested && field != COD_HOST_LAUNCH_PROJECT))
            return COD_HOST_LAUNCH_INVALID;
        remaining -= size;
    }
    if (remaining) return COD_HOST_LAUNCH_INVALID;
    if (!bytes) return COD_HOST_LAUNCH_READY;

    struct cod_text *values[COD_HOST_LAUNCH_FIELD_COUNT] = {0};
    off_t offset = sizeof(record);
    int status = COD_HOST_LAUNCH_READY;
    for (unsigned field = 0; field < COD_HOST_LAUNCH_FIELD_COUNT; ++field) {
        status = read_launch_path(descriptor, record.sizes[field], offset, &values[field]);
        if (status != COD_HOST_LAUNCH_READY) break;
        offset += (off_t)record.sizes[field];
    }
    cod_lang_host_arguments *prepared = *owner;
    if (status == COD_HOST_LAUNCH_READY && !prepared) {
        prepared = malloc(sizeof(*prepared));
        if (prepared) *prepared = (cod_lang_host_arguments){0};
        else status = COD_HOST_LAUNCH_OUT_OF_MEMORY;
    }
    if (status != COD_HOST_LAUNCH_READY) {
        for (unsigned field = 0; field < COD_HOST_LAUNCH_FIELD_COUNT; ++field)
            free(values[field]);
        return status;
    }
    memcpy(prepared->launch_paths, values, sizeof(values));
    *owner = prepared;
    return COD_HOST_LAUNCH_READY;
#else
    (void)paths;
    (void)owner;
    return COD_HOST_LAUNCH_INVALID;
#endif
}

int cod_lang_lexical_working_directory(void **allocations, void **result) {
    char *bytes = host_working_directory();
    if (!bytes) return errno == ENOMEM ? COD_WORKING_DIRECTORY_OUT_OF_MEMORY : COD_WORKING_DIRECTORY_UNAVAILABLE;
    struct cod_text *text = lexical_text(allocations, (const uint8_t *)bytes, strlen(bytes));
    free(bytes);
    if (!text) return COD_WORKING_DIRECTORY_OUT_OF_MEMORY;
    *result = text;
    return COD_WORKING_DIRECTORY_READY;
}

enum {
    COD_BYTE_STORAGE_DIRECT = 0,
    COD_BYTE_STORAGE_REGION = 1,
    COD_BYTE_STORAGE_LEXICAL = 2,
};

static const uint8_t *host_byte_data(const uint8_t *base, uint64_t count, void *owner,
                                    uint64_t offset, uint64_t storage) {
    switch (storage) {
    case COD_BYTE_STORAGE_DIRECT: return base;
    case COD_BYTE_STORAGE_REGION: return cod_lang_region_address(owner, offset, count);
    case COD_BYTE_STORAGE_LEXICAL: return cod_lang_lexical_span_address(owner, offset, count);
    default: return NULL;
    }
}

#include "cod_lang_path_provider.inc"

/* Byte loan ABI from uuid/Entropy.cod. Leave interpretation of the
   bytes and delivery of IOException to the requesting CoD operation. */
typedef struct cod_native_host_random_bytes_view0 {
    uint8_t *native_base;
    uint64_t count;
    void *owner;
    uint64_t offset;
    uint64_t storage;
} cod_native_host_random_bytes_view0;

uint32_t cod_native_host_random_bytes_impl(cod_native_host_random_bytes_view0 output, uint8_t *status) {
    *status = 1;
#if defined(__linux__) || defined(__APPLE__)
    if (output.count > 256) return 0;
    uint8_t *data = (uint8_t *)host_byte_data(output.native_base, output.count, output.owner,
                                             output.offset, output.storage);
    if (data && !getentropy(data, (size_t)output.count)) *status = 0;
#else
    (void)output;
#endif
    return 0;
}

uint64_t cod_lang_decode_utf8_span(uint64_t *result, uint64_t first, uint64_t past,
                                   const uint8_t *input, uint64_t size) {
    if (!result || !input || first >= past || past > size || size > PTRDIFF_MAX)
        return 0;
    uint32_t scalar;
    const size_t width = cod_utf8_decode(input + first, (size_t)(past - first), &scalar);
    if (width) *result = scalar;
    return width;
}

uint64_t cod_lang_read_text_scalar(const void *input, uint64_t offset, uint64_t width_only) {
    const struct cod_text *text = input;
    if (offset >= text->size) return UINT64_MAX;
    uint32_t scalar;
    const size_t width = cod_utf8_decode(text->bytes + offset, (size_t)(text->size - offset),
                                         width_only ? NULL : &scalar);
    if (width == 0) return UINT64_MAX;
    return width_only ? width : scalar;
}

static int utf8_boundary(const struct cod_text *text, uint64_t at) {
    return at == text->size || (text->bytes[at] & 0xc0) != 0x80;
}

int cod_lang_lexical_text_slice(void **allocations, const void *input, uint64_t first, uint64_t past,
                               void **result) {
    const struct cod_text *source = input;
    if (first > past || past > source->size || !utf8_boundary(source, first) || !utf8_boundary(source, past))
        return COD_TEXT_SLICE_INVALID;
    const uint64_t size = past - first;
    void *text = lexical_text(allocations, source->bytes + first, size);
    if (!text) return COD_TEXT_SLICE_OUT_OF_MEMORY;
    *result = text;
    return COD_TEXT_SLICE_READY;
}

static void release_builder(void *object) {
    struct cod_lexical_builder *builder = object;
    free(builder->bytes);
    free(builder);
}

static int append_builder_bytes(struct cod_lexical_builder *builder, const uint8_t *bytes, uint64_t size, int self) {
    if (size == 0)
        return 1;
    if (size > SIZE_MAX - builder->size)
        return 0;
    const size_t end = builder->size + (size_t)size;
    if (end > builder->capacity) {
        size_t capacity = builder->capacity ? builder->capacity : 16;
        if (capacity < end)
            capacity = capacity <= SIZE_MAX / 2 ? capacity * 2 : end;
        if (capacity < end)
            capacity = end;
        uint8_t *grown = realloc(builder->bytes, capacity);
        if (!grown)
            return 0;
        builder->bytes = grown;
        builder->capacity = capacity;
    }
    memcpy(builder->bytes + builder->size, self ? builder->bytes : bytes, (size_t)size);
    builder->size = end;
    return 1;
}

int cod_lang_builder_append_text(void *target, const void *input) {
    const struct cod_text *source = input;
    return append_builder_bytes(target, source->bytes, source->size, 0);
}

int cod_lang_builder_append_builder(void *target, const void *input) {
    const struct cod_lexical_builder *source = input;
    return append_builder_bytes(target, source->bytes, source->size, target == input);
}

int cod_lang_builder_append_utf8_span(void *target, const uint8_t *input, uint64_t size,
                                      uint64_t first, uint64_t past) {
    if (first > past || past > size || size > PTRDIFF_MAX)
        return COD_UTF8_SPAN_INVALID;
    if (first == past)
        return COD_UTF8_SPAN_APPENDED;
    if (!input || !cod_utf8_valid(input + first, (size_t)(past - first)))
        return COD_UTF8_SPAN_INVALID;
    return append_builder_bytes(target, input + first, past - first, 0)
        ? COD_UTF8_SPAN_APPENDED : COD_UTF8_SPAN_OUT_OF_MEMORY;
}

void *cod_lang_lexical_builder_create(void **allocations, const void *left, const void *right, uint32_t builders) {
    struct cod_lexical_builder *builder = calloc(1, sizeof(*builder));
    if (!builder)
        return NULL;
    const void *pieces[] = {left, right};
    for (unsigned i = 0; i != 2; ++i) {
        if (!pieces[i])
            continue;
        const int appended = builders & (1u << i) ? cod_lang_builder_append_builder(builder, pieces[i])
                                                 : cod_lang_builder_append_text(builder, pieces[i]);
        if (!appended) {
            release_builder(builder);
            return NULL;
        }
    }
    publish_lexical_allocation(allocations, &builder->allocation, release_builder);
    return builder;
}

void *cod_lang_lexical_builder_finish(void **allocations, const void *input) {
    const struct cod_lexical_builder *builder = input;
    return lexical_text(allocations, builder->bytes, builder->size);
}

uint64_t cod_lang_lexical_builder_size(const void *input) {
    const struct cod_lexical_builder *builder = input;
    return builder->size;
}

uint64_t cod_lang_region_builder_finish(void *owner, const void *input, void **result) {
    *result = NULL;
    const struct cod_lexical_builder *builder = input;
    const uint64_t size = builder->size;
    const uint64_t offset = reserve_region_text(owner, size);
    if (offset >= COD_RUNTIME_REGION_IO) return offset;
    const uint64_t extent = sizeof(struct cod_text) + size + 1;
    struct cod_text *text = cod_lang_region_address(owner, offset, extent);
    initialize_text(text, builder->bytes, size);
    *result = text;
    return 0;
}

void cod_lang_lexical_allocations_release(void *allocations) {
    struct cod_lexical_allocation *object = allocations;
    while (object) {
        struct cod_lexical_allocation *previous = object->previous;
        object->release(object);
        object = previous;
    }
}

static int grow_cause_history(void) {
    const size_t limit = SIZE_MAX / sizeof(*cod_causes.records);
    if (cod_causes.capacity == limit)
        return 0;
    size_t capacity = cod_causes.capacity ? cod_causes.capacity : 1;
    if (cod_causes.capacity)
        capacity = capacity <= limit / 2 ? capacity * 2 : limit;
    struct cod_cause *records = (struct cod_cause *)realloc(cod_causes.records, capacity * sizeof(*records));
    if (!records)
        return 0;
    cod_causes.records = records;
    cod_causes.capacity = capacity;
    return 1;
}

uint64_t cod_lang_exception_chain(uint64_t category, uint64_t site, uint64_t requested,
                                  uint64_t available, uint64_t cause, uint64_t *status) {
    if (cod_causes.size == cod_causes.capacity && !grow_cause_history()) {
        status[0] = COD_EXCEPTION_out_of_memory;
        return 0;
    }
    const struct cod_cause value = {category, site, requested, available, cause};
    cod_causes.records[cod_causes.size++] = value;
    return cod_causes.size;
}

static const struct cod_cause *read_cause(uint64_t cause) {
    /* Keep physical history checks active independently of source bounds policy. */
    if (!cause || cause > cod_causes.size)
        cod_lang_fail("invalid execution-local exception cause");
    return &cod_causes.records[cause - 1];
}

uint64_t cod_lang_exception_count(uint64_t cause) {
    uint64_t count = 0;
    while (cause) {
        cause = read_cause(cause)->cause;
        ++count;
    }
    return count;
}

uint64_t cod_lang_exception_cause(uint64_t cause, uint64_t index, uint64_t *result, uint64_t check_bounds) {
    const uint64_t requested = index;
    while (index && (cause || !check_bounds)) {
        cause = read_cause(cause)->cause;
        --index;
    }
    if (check_bounds && !cause) {
        result[0] = requested - index;
        return 0;
    }
    const struct cod_cause *value = read_cause(cause);
    result[0] = value->site;
    result[1] = value->requested;
    result[2] = value->available;
    result[3] = value->cause;
    result[4] = value->category;
    return 1;
}

static void format_bound_number(char *text, size_t size, uint64_t value, int is_signed) {
    if (is_signed && value > INT64_MAX)
        snprintf(text, size, "-%" PRIu64, UINT64_C(0) - value);
    else
        snprintf(text, size, "%" PRIu64, value);
}

void cod_lang_report_index_bounds(uint64_t index, uint64_t stop, uint64_t start,
                                 uint64_t step, uint64_t format) {
    if (!(format & COD_LANG_BOUNDS_RANGE)) {
        fprintf(stderr, " (requested=%" PRIu64 ", available=%" PRIu64 ", bounds=0 .. %" PRIu64 ")\n",
                index, stop, stop);
        return;
    }
    char requested[21], first[21], last[21], advance[21];
    const int signed_coordinate = (format & COD_LANG_BOUNDS_SIGNED_COORDINATE) != 0;
    format_bound_number(requested, sizeof(requested), index, (format & COD_LANG_BOUNDS_SIGNED_INDEX) != 0);
    format_bound_number(first, sizeof(first), start, signed_coordinate);
    format_bound_number(last, sizeof(last), stop, signed_coordinate);
    const char *delimiter = format & COD_LANG_BOUNDS_INCLUSIVE ? "..=" : "..";
    if (format & COD_LANG_BOUNDS_STEP_FREE) {
        fprintf(stderr, " (requested=%s, bounds=%s %s %s)\n", requested, first, delimiter, last);
        return;
    }
    format_bound_number(advance, sizeof(advance), step, (format & COD_LANG_BOUNDS_SIGNED_STEP) != 0);
    fprintf(stderr, " (requested=%s, bounds=%s %s %s by %s)\n", requested, first, delimiter, last, advance);
}

void cod_lang_uncaught_index_range(const char *name, uint64_t site, uint64_t index,
                                   uint64_t stop, uint64_t start, uint64_t step, uint64_t format) {
    print_site(site);
    fprintf(stderr, "uncaught %s", name ? name : COD_LANG_EXCEPTION_MODULE "::IndexOutOfBoundsError");
    cod_lang_report_index_bounds(index, stop, start, step, format);
    cod_lang_exception_finish();
    exit(70);
}

static void print_exception(const char *prefix, const struct cod_cause *value) {
    if (!value->category || value->category >= sizeof(cod_exception_names) / sizeof(*cod_exception_names))
        cod_lang_fail("invalid intrinsic exception category");
    print_site(value->site);
    fprintf(stderr, "%s %s (site=%" PRIu64 ", requested=%" PRIu64 ", available=%" PRIu64 ")\n",
            prefix, cod_exception_names[value->category], value->site, value->requested, value->available);
}

void cod_lang_uncaught(uint64_t category, uint64_t site, uint64_t requested, uint64_t available, uint64_t cause) {
    const struct cod_cause head = {category, site, requested, available, cause};
    print_exception("uncaught", &head);
    while (cause) {
        const struct cod_cause *value = read_cause(cause);
        print_exception("caused by", value);
        cause = value->cause;
    }
    cod_lang_exception_finish();
    exit(70);
}

void cod_lang_uncaught_nominal(const char *name, uint64_t site) {
    print_site(site);
    fprintf(stderr, "uncaught %s\n", name);
    cod_lang_exception_finish();
    exit(70);
}

void cod_lang_print_i64(int64_t value) {
    printf("%" PRId64 "\n", value);
}

void cod_lang_print_u64(uint64_t value) {
    printf("%" PRIu64 "\n", value);
}

void cod_lang_print_f32(float value) {
    printf("%.9g\n", (double)value);
}

void cod_lang_print_f64(double value) {
    printf("%.17g\n", value);
}

void cod_lang_print_bool(uint32_t value) {
    puts(value ? "true" : "false");
}
