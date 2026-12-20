/* Private link interface for emitted CoD programs and their runtime. */
#ifndef COD_LANG_RUNTIME_H
#define COD_LANG_RUNTIME_H

#include <stdint.h>
#include "../include/cod_region_storage.h"

#ifdef __cplusplus
extern "C" {
#define COD_RUNTIME_NORETURN [[noreturn]]
#define COD_RUNTIME_NOEXCEPT noexcept
#else
#define COD_RUNTIME_NORETURN _Noreturn
#define COD_RUNTIME_NOEXCEPT
#endif

/* Supplied by the emitted program. The returned spelling is program-owned. */
const char *cod_lang_exception_site(uint64_t site);

COD_RUNTIME_NORETURN void cod_lang_fail(const char *message);
void *cod_lang_callable_create(uint64_t fixed, uint64_t count, void *const *children,
                               const uint64_t *offsets, uint64_t *status);
void *cod_lang_callable_copy(const void *source, uint64_t *status);
void cod_lang_callable_free(void *image);
void *cod_lang_defer_allocate(uint64_t bytes, uint64_t *status);
void cod_lang_defer_free(void *record);
void *cod_lang_acquire_exception_region(uint64_t capacity, uint64_t root_size, uint64_t root_alignment);
void *cod_lang_exception_storage(void *owner);
void cod_lang_pin_exception_identity(void *owner);
void cod_lang_unpin_exception_identity(void *owner);
void cod_lang_release_exception_region(void *owner);
void *cod_lang_region_acquire(uint64_t capacity);
/* Successful offsets are at most PTRDIFF_MAX. */
#define COD_RUNTIME_REGION_FULL UINT64_MAX
#define COD_RUNTIME_REGION_NO_BACKING (UINT64_MAX - UINT64_C(1))
#define COD_RUNTIME_REGION_INVALID (UINT64_MAX - UINT64_C(2))
#define COD_RUNTIME_REGION_NO_SPACE (UINT64_MAX - UINT64_C(3))
#define COD_RUNTIME_REGION_IO (UINT64_MAX - UINT64_C(4))
#define COD_RUNTIME_DBMR_EXISTS (UINT64_MAX - UINT64_C(5))
#define COD_RUNTIME_DBMR_CROSS_FILESYSTEM (UINT64_MAX - UINT64_C(6))
#define COD_RUNTIME_DBMR_WIDTH_MISMATCH (UINT64_MAX - UINT64_C(7))
#define COD_RUNTIME_REGION_NO_LIMIT UINT64_MAX
/* Private Linux acquisition. Initial extent is the checked end of the first
   allocation. NO_LIMIT omits the hard budget. Returns zero and publishes the
   controller on success. Otherwise the receiving word is untouched. */
uint64_t cod_lang_region_acquire_growable(uint64_t capacity_hint, uint64_t max_capacity,
                                          uint64_t initial_extent, void **result);
/* Private compiler workspace with stable virtual reservation and sparse activation. */
uint64_t cod_lang_region_acquire_workspace(uint64_t max_capacity, uint64_t initial_extent, void **result);
/* Acquire a graph backing with its format and root extent prepared.
   max_backing_size counts the header, alignment padding and root. The
   workspace variant reserves its full address span and activates it sparsely.
   Publish the controller only after preparing the header and root storage. */
uint64_t cod_lang_graph_region_acquire(uint64_t capacity_hint, uint64_t max_backing_size,
                                      uint64_t ptr_bits, uint64_t root_bytes, uint64_t root_alignment,
                                      uint64_t workspace, void **result);
/* Acquire private file backing on the publication hint's filesystem. The
   hint need not exist. The builder holds no public name. */
uint64_t cod_lang_dbmr_region_acquire(const char *publish_hint, uint64_t capacity_hint,
                                     uint64_t max_backing_size, uint64_t ptr_bits,
                                     uint64_t root_bytes, uint64_t root_alignment, void **result);
/* The compiler supplies canonical bytes describing the defining root, its
   reachable interpretation and target ABI. The validator checks that
   interpretation against the bounded, immutable graph bytes and returns
   a region status (zero on success). */
typedef uint64_t (*cod_lang_dbmr_validator)(const unsigned char *graph, uint64_t extent,
                                           uint64_t root_offset, uint64_t ptr_bits);
typedef struct cod_lang_dbmr_walk cod_lang_dbmr_walk;
typedef uint64_t (*cod_lang_dbmr_visit)(cod_lang_dbmr_walk *walk, const unsigned char *bytes, uint64_t offset);
/* A generated visitor submits offsets with their complete target geometry.
   Interpretation numbers are private to one generated graph validator. */
uint64_t cod_lang_dbmr_check_graph(const unsigned char *graph, uint64_t extent, uint64_t root_offset,
                                  uint64_t root_bytes, uint64_t root_alignment, cod_lang_dbmr_visit root);
uint64_t cod_lang_dbmr_check_target(cod_lang_dbmr_walk *walk, uint64_t offset, uint64_t bytes,
                                   uint64_t alignment, uint64_t interpretation, cod_lang_dbmr_visit visit);
typedef struct cod_lang_dbmr_schema {
    const void *identity;
    uint64_t identity_bytes;
    uint64_t root_bytes;
    uint64_t root_alignment;
    cod_lang_dbmr_validator validate;
} cod_lang_dbmr_schema;
/* Publish consumes the live private region at entry, also on failure. */
uint64_t cod_lang_dbmr_publish(void *owner, const char *filename, const cod_lang_dbmr_schema *schema);
/* The caller supplies the expected width before opening. A successful
   result is a readonly owner with the graph extent as its capacity.
   Failure leaves the receiving word untouched. */
uint64_t cod_lang_dbmr_open(const char *filename, uint64_t ptr_bits, const cod_lang_dbmr_schema *schema,
                            void **result);
/* Ordinary native work storage has width zero. */
uint64_t cod_lang_graph_region_ptr_bits(const void *owner);
enum cod_runtime_graph_region_kind {
    COD_RUNTIME_REGION_UNKNOWN = 0,
    COD_RUNTIME_REGION_RAM = 1,
    COD_RUNTIME_REGION_DBMR_BUILDER = 2,
    COD_RUNTIME_REGION_DBMR_READER = 3,
};
uint64_t cod_lang_graph_region_kind(const void *owner);
/* The owner must be a live graph backing. The root offset is always positive. */
uint64_t cod_lang_graph_region_root_offset(const void *owner);
uint64_t cod_lang_region_reserve(void *owner, uint64_t bytes, uint64_t alignment);
/* Reserve a distinct byte once for a stateless type in this live owner. */
uint64_t cod_lang_region_singleton(void *owner, uint64_t module, uint64_t declaration);
void *cod_lang_region_address(void *owner, uint64_t offset, uint64_t bytes);
/* The live owner holds the current selection. An explicit managed
   construction saves the previous value in its own activation. */
typedef struct cod_lang_manager_selection {
    uint64_t locator;
    uint64_t discriminator;
} cod_lang_manager_selection;
/* A null result selects fresh storage. The owner control stays live and
   synchronous nested construction restores the selection before returning. */
const cod_lang_manager_selection *cod_lang_region_current_manager(void *owner);
void cod_lang_region_install_manager(void *owner, cod_lang_manager_selection *saved,
                                     uint64_t locator, uint64_t discriminator);
void cod_lang_region_restore_manager(void *owner, const cod_lang_manager_selection *saved);
/* Available bytes in the current mapping, subject to the owner's hard budget. */
uint64_t cod_lang_region_remaining(const void *owner);
void cod_lang_region_release(void *owner);
void *cod_lang_acquire_deferred_aggregate(uint64_t members, uint64_t *failure_category);
/* A zero format carries the compact pair: requested index and length.
   A nonzero format supplies a range with the second word as its stop. */
enum cod_lang_bounds_format {
    COD_LANG_BOUNDS_RANGE = 1,
    COD_LANG_BOUNDS_INCLUSIVE = 2,
    COD_LANG_BOUNDS_SIGNED_COORDINATE = 4,
    COD_LANG_BOUNDS_SIGNED_STEP = 8,
    COD_LANG_BOUNDS_SIGNED_INDEX = 16,
    COD_LANG_BOUNDS_STEP_FREE = 32,
};
void cod_lang_report_index_bounds(uint64_t index, uint64_t stop, uint64_t start,
                                 uint64_t step, uint64_t format);
COD_RUNTIME_NORETURN void cod_lang_uncaught_index_range(const char *name, uint64_t site, uint64_t index,
                                                       uint64_t stop, uint64_t start, uint64_t step, uint64_t format);
void cod_lang_retain_deferred_failure_range(void *aggregate, uint64_t position, uint64_t category, uint64_t site,
                                            uint64_t requested, uint64_t available, uint64_t cause, void *owner,
                                            uint64_t object, uint64_t start, uint64_t step, uint64_t format);
void cod_lang_retain_deferred_failure(void *aggregate, uint64_t position, uint64_t category, uint64_t site,
                                      uint64_t requested, uint64_t available, uint64_t cause, void *owner,
                                      uint64_t object);
void *cod_lang_lexical_text_create(void **allocations, const void *input);
uint64_t cod_lang_region_text_create(void *owner, const void *input, const void *source_owner, void **result);
uint64_t cod_lang_region_builder_finish(void *owner, const void *input, void **result);
uint64_t cod_lang_lexical_builder_size(const void *input);
void *cod_lang_native_text_snapshot(const void *input, int c_string);

typedef struct cod_lang_host_arguments cod_lang_host_arguments;
enum cod_host_arguments_status {
    COD_HOST_ARGUMENTS_READY,
    COD_HOST_ARGUMENTS_INVALID,
    COD_HOST_ARGUMENTS_OUT_OF_MEMORY,
};
/* For positive argc the host supplies argc readable pointers. Non-null
   items must be readable NUL-terminated strings throughout the call.
   Publish result only on success. Write bad_index only on INVALID, using
   UINT64_MAX when the vector itself is invalid. */
int cod_lang_host_arguments_snapshot(int argc, char *const *argv,
                                     cod_lang_host_arguments **result, uint64_t *bad_index);
uint64_t cod_lang_host_arguments_count(const cod_lang_host_arguments *arguments);
/* The immutable CString payload is borrowed until release. Out of range
   returns NULL, including index zero for an empty snapshot. */
const void *cod_lang_host_arguments_at(const cod_lang_host_arguments *arguments, uint64_t index);
void cod_lang_host_arguments_release(cod_lang_host_arguments *arguments);

enum cod_host_path {
    COD_HOST_EXECUTABLE = 1,
    COD_HOST_LAUNCH_DIR = 2,
    COD_HOST_ENTRY_MODULE_PATH = 4,
    COD_HOST_LAUNCHER_EXECUTABLE = 8,
    COD_HOST_ENTRY_MODULE_DIR = 16,
    COD_HOST_PROJECT_ROOT = 32,
};
#define COD_HOST_LAUNCH_METADATA (COD_HOST_ENTRY_MODULE_PATH | COD_HOST_LAUNCHER_EXECUTABLE | \
    COD_HOST_ENTRY_MODULE_DIR | COD_HOST_PROJECT_ROOT)
enum cod_host_paths_status {
    COD_HOST_PATHS_READY,
    COD_HOST_EXECUTABLE_UNAVAILABLE,
    COD_HOST_LAUNCH_DIR_UNAVAILABLE,
    COD_HOST_PATHS_OUT_OF_MEMORY,
};
/* Prepare the requested paths once before publishing the invocation. The
   owner is either NULL or the unpublished argv snapshot. Failure leaves it
   untouched. Success extends it or creates a path-only owner. */
int cod_lang_host_paths_prepare(unsigned requested, cod_lang_host_arguments **owner);
const void *cod_lang_host_path(const cod_lang_host_arguments *owner, unsigned path);

/* The caller supplies length bytes and a trailing NUL. On success it owns
   the returned spelling and releases it with free. Errors leave both outputs alone. */
int cod_lang_host_path_resolve(const char *path, size_t length, char **resolved, size_t *resolved_length);

enum cod_host_launch_status {
    COD_HOST_LAUNCH_READY,
    COD_HOST_LAUNCH_INVALID,
    COD_HOST_LAUNCH_OUT_OF_MEMORY,
};
/* Private setup for an invocation with checked launch metadata demand. The
   claim detaches only a matching child locator. A negative claim denotes
   absence (-1) or failure after recognizing the handoff (-2). */
int cod_lang_host_launch_claim(void);
int cod_lang_host_launch_prepare(int descriptor, unsigned paths, cod_lang_host_arguments **owner);
void cod_lang_host_launch_close(int descriptor);
char *cod_lang_host_executable_path(void);

enum cod_working_directory_status {
    COD_WORKING_DIRECTORY_READY,
    COD_WORKING_DIRECTORY_UNAVAILABLE,
    COD_WORKING_DIRECTORY_OUT_OF_MEMORY,
};
/* Attach a fresh immutable CString to the caller's lexical allocations.
   On failure leave the allocation chain and result unchanged. */
int cod_lang_lexical_working_directory(void **allocations, void **result);

void *cod_lang_lexical_extent_allocate(void **allocations, uint64_t bytes, uint64_t alignment);
/* Private activation storage. Keep the zero-initialized record outside
   its span. The default graph prefix precedes every payload reservation.
   Existing stable allocations remain on the separate list. */
typedef struct cod_lang_lexical_span {
    /* The graph resolver can borrow this controller without taking custody. */
    cod_region_storage storage;
    size_t page;
} cod_lang_lexical_span;
#define COD_RUNTIME_LEXICAL_SPAN_WORDS 8
uint64_t cod_lang_lexical_span_reserve(cod_lang_lexical_span *span, uint64_t bytes, uint64_t alignment);
void *cod_lang_lexical_span_address(const cod_lang_lexical_span *span, uint64_t offset, uint64_t bytes);
void cod_lang_lexical_span_release(cod_lang_lexical_span *span);
enum cod_text_slice_status {
    COD_TEXT_SLICE_READY,
    COD_TEXT_SLICE_INVALID,
    COD_TEXT_SLICE_OUT_OF_MEMORY,
};
int cod_lang_lexical_text_slice(void **allocations, const void *input, uint64_t first, uint64_t past,
                               void **result);
/* A nonzero width publishes one scalar into the caller's word. */
uint64_t cod_lang_decode_utf8_span(uint64_t *result, uint64_t first, uint64_t past,
                                   const uint8_t *input, uint64_t size);
/* Reads a scalar or its encoded width. UINT64_MAX means an invalid offset. */
uint64_t cod_lang_read_text_scalar(const void *input, uint64_t offset, uint64_t width_only);
void *cod_lang_lexical_builder_create(void **allocations, const void *left, const void *right, uint32_t builders);
int cod_lang_builder_append_text(void *target, const void *input);
int cod_lang_builder_append_builder(void *target, const void *input);
enum cod_utf8_span_status {
    COD_UTF8_SPAN_INVALID,
    COD_UTF8_SPAN_APPENDED,
    COD_UTF8_SPAN_OUT_OF_MEMORY,
};
int cod_lang_builder_append_utf8_span(void *target, const uint8_t *input, uint64_t size,
                                      uint64_t first, uint64_t past);
void *cod_lang_lexical_builder_finish(void **allocations, const void *input);
void cod_lang_lexical_allocations_release(void *allocations);

void cod_lang_exception_finish(void) COD_RUNTIME_NOEXCEPT;
uint64_t cod_lang_exception_chain(uint64_t category, uint64_t site, uint64_t requested,
                                  uint64_t available, uint64_t cause, uint64_t *status);
uint64_t cod_lang_exception_count(uint64_t cause);
uint64_t cod_lang_exception_cause(uint64_t cause, uint64_t index, uint64_t *result, uint64_t check_bounds);
COD_RUNTIME_NORETURN void cod_lang_uncaught(uint64_t category, uint64_t site, uint64_t requested,
                                             uint64_t available, uint64_t cause);
COD_RUNTIME_NORETURN void cod_lang_uncaught_nominal(const char *name, uint64_t site);

void cod_lang_print_i64(int64_t value);
void cod_lang_print_u64(uint64_t value);
void cod_lang_print_f32(float value);
void cod_lang_print_f64(double value);
void cod_lang_print_bool(uint32_t value);

#undef COD_RUNTIME_NOEXCEPT
#undef COD_RUNTIME_NORETURN
#ifdef __cplusplus
}
#endif

#endif
