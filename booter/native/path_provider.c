#define _XOPEN_SOURCE 700

#include "path_owner.h"
#include "toolchain_path.h"

#include "runtime/cod_lang_runtime.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

cod_booter_path_owner *cod_booter_path_destination(cod_native_PathOwner_borrow loan) {
    if (!loan.payload || loan.payload != loan.owner || (uint64_t)(uintptr_t)loan.owner != loan.owner) return NULL;
    return (cod_booter_path_owner *)(uintptr_t)loan.owner;
}

static const cod_booter_path_owner *canonical_path(cod_native_PathOwner_borrow loan) {
    const cod_booter_path_owner *owner = cod_booter_path_destination(loan);
    return owner && owner->state == COD_BOOTER_PATH_CANONICAL ? owner : NULL;
}

cod_native_status cod_native_PathOwner_construct_impl(uint64_t *resource, cod_native_PathOwner_failure *error) {
    cod_booter_path_owner *owner = calloc(1, sizeof(*owner));
    if (!owner) {
        error->os_error = ENOMEM;
        return COD_NATIVE_FAILURE;
    }
    *resource = (uint64_t)(uintptr_t)owner;
    return COD_NATIVE_OK;
}

void cod_native_PathOwner_destroy_impl(uint64_t resource) {
    cod_booter_path_owner *owner = (cod_booter_path_owner *)(uintptr_t)resource;
    if (!owner) return;
    free((void *)owner->bytes);
    free(owner);
}

cod_native_status cod_native_Path_construct_impl(cod_native_PathOwner_borrow loan, uint64_t *resource,
                                                cod_native_Path_failure *error) {
    const cod_booter_path_owner *owner = cod_booter_path_destination(loan);
    if (!owner || owner->state == COD_BOOTER_PATH_EMPTY) {
        error->status = 1;
        return COD_NATIVE_FAILURE;
    }
    *resource = (uint64_t)(uintptr_t)owner->bytes;
    return COD_NATIVE_OK;
}

bool cod_booter_copy_written_path(cod_booter_path_owner *destination, const char *path) {
    if (!destination || destination->state != COD_BOOTER_PATH_EMPTY || !path) return false;
    char *copy = strdup(path);
    if (!copy) return false;
    *destination = (cod_booter_path_owner){copy, strlen(copy), COD_BOOTER_PATH_WRITTEN};
    return true;
}

cod_native_status cod_native_prepare_written_path_impl(cod_native_PathOwner_borrow loan,
    const char *path, COD_BOOL *result) {
    *result = cod_booter_copy_written_path(cod_booter_path_destination(loan), path);
    return COD_NATIVE_OK;
}

static int prepare_canonical(cod_booter_path_owner *destination, const char *path, size_t length) {
    if (destination->state != COD_BOOTER_PATH_EMPTY) return EINVAL;
    char *canonical;
    size_t resolved_length;
    const int error = cod_lang_host_path_resolve(path, length, &canonical, &resolved_length);
    if (error) return error;
    *destination = (cod_booter_path_owner){canonical, resolved_length, COD_BOOTER_PATH_CANONICAL};
    return 0;
}

cod_native_status cod_native_prepare_root_impl(cod_native_PathOwner_borrow loan, cod_native_Path_borrow input,
                                               uint64_t *result) {
    cod_booter_path_owner *destination = cod_booter_path_destination(loan);
    const cod_booter_path_owner *root = cod_booter_path_selected(input);
    if (!destination || !root) return COD_NATIVE_BOUNDARY_ERROR;
    *result = (uint64_t)prepare_canonical(destination, root->bytes, root->length);
    return COD_NATIVE_OK;
}

static const char *candidate_path(const uint8_t *bytes, uint64_t count, uint64_t used) {
    if (!bytes || !used || used >= count || used >= (uint64_t)PTRDIFF_MAX ||
        bytes[0] != '/' || bytes[used] != 0 || memchr(bytes, 0, (size_t)used)) return NULL;
    return (const char *)bytes;
}

cod_native_status cod_native_probe_candidate_path_impl(
    cod_native_probe_candidate_path_view0 candidate, uint64_t used, uint64_t *result) {
    const char *path = candidate_path(cod_native_probe_candidate_path_view0_data(candidate), candidate.count, used);
    if (!path) {
        *result = EINVAL;
        return COD_NATIVE_OK;
    }
    struct stat info;
    if (lstat(path, &info) == 0) *result = 0;
    else if (errno == ENOENT || errno == ENOTDIR) *result = UINT64_MAX;
    else *result = (uint64_t)errno;
    return COD_NATIVE_OK;
}

cod_native_status cod_native_prepare_candidate_path_impl(
    cod_native_PathOwner_borrow loan, cod_native_prepare_candidate_path_view1 candidate,
    uint64_t used, uint64_t *result) {
    cod_booter_path_owner *destination = cod_booter_path_destination(loan);
    if (!destination) return COD_NATIVE_BOUNDARY_ERROR;
    const char *path = candidate_path(cod_native_prepare_candidate_path_view1_data(candidate), candidate.count, used);
    *result = (uint64_t)(path ? prepare_canonical(destination, path, used) : EINVAL);
    return COD_NATIVE_OK;
}

cod_native_status cod_native_BundledDirectory_construct_impl(
    uint64_t *resource, cod_native_BundledDirectory_failure *failure) {
    char *directory = cod_booter_toolchain_path("lib/cod", true);
    if (!directory) {
        failure->os_error = (uint64_t)errno;
        return COD_NATIVE_FAILURE;
    }
    *resource = (uint64_t)(uintptr_t)directory;
    return COD_NATIVE_OK;
}

void cod_native_BundledDirectory_destroy_impl(uint64_t resource) {
    free((void *)(uintptr_t)resource);
}

static const char *bundle_directory(cod_native_BundledDirectory_borrow loan) {
    if (!loan.owner || loan.payload != loan.owner || (uint64_t)(uintptr_t)loan.owner != loan.owner)
        return NULL;
    return (const char *)(uintptr_t)loan.owner;
}

int cod_native_use_bundled_directory_validate_impl(
    cod_native_BundledDirectory_borrow loan, const cod_native_use_bundled_directory_arrays *views) {
    const char *directory = bundle_directory(loan);
    return directory && views->array0.base == (const uint8_t *)directory &&
        views->array0.count == strlen(directory);
}

cod_native_status cod_native_use_bundled_directory_impl(
    cod_native_BundledDirectory_borrow loan, cod_native_use_bundled_directory_callback run,
    void *context, uint8_t *result) {
    const char *directory = bundle_directory(loan);
    if (!directory) return COD_NATIVE_BOUNDARY_ERROR;
    const cod_native_use_bundled_directory_arrays views = {{(const uint8_t *)directory, strlen(directory)}};
    const cod_native_here_step completion = run(context, &views, result);
    return completion == COD_NATIVE_HERE_INVALID ? COD_NATIVE_BOUNDARY_ERROR : COD_NATIVE_OK;
}

cod_native_status cod_native_path_ready_impl(cod_native_PathOwner_borrow loan, COD_BOOL *result) {
    if (!cod_booter_path_destination(loan)) return COD_NATIVE_BOUNDARY_ERROR;
    *result = canonical_path(loan) != NULL;
    return COD_NATIVE_OK;
}

int cod_native_path_key_loan_validate_impl(cod_native_PathOwner_borrow loan,
                                          const cod_native_path_key_loan_arrays *views) {
    const cod_booter_path_owner *path = canonical_path(loan);
    return path && views->array0.base == (const uint8_t *)path->bytes && views->array0.count == path->length;
}

cod_native_status cod_native_path_key_loan_impl(cod_native_PathOwner_borrow loan, cod_native_path_key_loan_callback run,
                                                void *context, uint8_t *result) {
    const cod_booter_path_owner *path = canonical_path(loan);
    if (!path) return COD_NATIVE_BOUNDARY_ERROR;
    const cod_native_path_key_loan_arrays views = {{(const uint8_t *)path->bytes, path->length}};
    const cod_native_here_step completion = run(context, &views, result);
    return completion == COD_NATIVE_HERE_INVALID ? COD_NATIVE_BOUNDARY_ERROR : COD_NATIVE_OK;
}
