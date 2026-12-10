#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "path_owner.h"

#include "cod_source.h"

static uint64_t source_error_number(cod_source_error error) {
  if (error.system_error) return error.system_error;
  switch (error.status) {
#ifdef _WIN32
  case COD_SOURCE_NOT_REGULAR: return ERROR_INVALID_PARAMETER;
  case COD_SOURCE_TOO_LARGE: return ERROR_FILE_TOO_LARGE;
  case COD_SOURCE_NO_MEMORY: return ERROR_NOT_ENOUGH_MEMORY;
  case COD_SOURCE_CHANGED: return ERROR_RETRY;
  default: return ERROR_GEN_FAILURE;
#else
  case COD_SOURCE_NOT_REGULAR: return EINVAL;
  case COD_SOURCE_TOO_LARGE: return EFBIG;
  case COD_SOURCE_NO_MEMORY: return ENOMEM;
  case COD_SOURCE_CHANGED: return EAGAIN;
  default: return EIO;
#endif
  }
}

typedef struct {
  cod_source_file file;
  cod_source_file_info info;
  size_t received;
} source_file;

static source_file *selected_file(cod_native_SourceFile_borrow file) {
  return file.payload == file.owner ? (source_file *)(uintptr_t)file.payload : NULL;
}

static cod_source_revision *selected_revision(cod_native_SourceRevision_borrow revision) {
  return revision.payload == revision.owner ? (cod_source_revision *)(uintptr_t)revision.payload : NULL;
}

cod_native_status cod_native_SourceRevision_construct_impl(uint64_t *resource,
                                                            cod_native_SourceRevision_failure *failure) {
  cod_source_revision *revision = cod_source_create();
  if (!revision) {
    failure->os_error = source_error_number((cod_source_error){COD_SOURCE_NO_MEMORY, 0});
    return COD_NATIVE_FAILURE;
  }
  *resource = (uint64_t)(uintptr_t)revision;
  return COD_NATIVE_OK;
}

cod_native_status cod_native_SourceFile_construct_impl(cod_native_Path_borrow path, uint64_t *resource,
                                                        cod_native_SourceFile_failure *failure) {
  const cod_booter_path_owner *selected = cod_booter_path_selected(path);
  if (!selected) return COD_NATIVE_BOUNDARY_ERROR;
  source_file *file = malloc(sizeof(*file));
  if (!file) {
    failure->os_error = source_error_number((cod_source_error){COD_SOURCE_NO_MEMORY, 0});
    return COD_NATIVE_FAILURE;
  }
  cod_source_error error = {COD_SOURCE_OK, 0};
  error.status = cod_source_file_open(selected->bytes, &file->file, &error.system_error);
  if (error.status != COD_SOURCE_OK) {
    free(file);
    failure->os_error = source_error_number(error);
    return COD_NATIVE_FAILURE;
  }
  file->info = (cod_source_file_info){0, 0, 0};
  file->received = 0;
  *resource = (uint64_t)(uintptr_t)file;
  return COD_NATIVE_OK;
}

void cod_native_SourceFile_destroy_impl(uint64_t resource) {
  source_file *file = (source_file *)(uintptr_t)resource;
  cod_source_file_close(file->file);
  free(file);
}

cod_native_status cod_native_source_file_is_sealed_impl(cod_native_SourceFile_borrow loan, uint64_t *result) {
  const source_file *file = selected_file(loan);
  if (!file) return COD_NATIVE_BOUNDARY_ERROR;
#if defined(__linux__)
  const int required = F_SEAL_WRITE | F_SEAL_GROW | F_SEAL_SHRINK;
  const int seals = fcntl(file->file.descriptor, F_GET_SEALS);
  *result = seals >= 0 && (seals & required) == required;
#else
  *result = 0;
#endif
  return COD_NATIVE_OK;
}

cod_native_status cod_native_inspect_source_file_impl(cod_native_SourceFile_borrow loan, uint64_t *result) {
  source_file *file = selected_file(loan);
  if (!file) return COD_NATIVE_BOUNDARY_ERROR;
  cod_source_error error = {COD_SOURCE_OK, 0};
  error.status = cod_source_file_inspect(file->file, &file->info, &error.system_error);
  *result = error.status == COD_SOURCE_OK ? 0 : source_error_number(error);
  return COD_NATIVE_OK;
}

cod_native_status cod_native_source_file_size_impl(cod_native_SourceFile_borrow loan, uint64_t *result) {
  const source_file *file = selected_file(loan);
  if (!file) return COD_NATIVE_BOUNDARY_ERROR;
  *result = file->info.size;
  return COD_NATIVE_OK;
}

cod_native_status cod_native_source_file_modified_high_impl(cod_native_SourceFile_borrow loan, uint64_t *result) {
  const source_file *file = selected_file(loan);
  if (!file) return COD_NATIVE_BOUNDARY_ERROR;
  *result = file->info.modified_high;
  return COD_NATIVE_OK;
}

cod_native_status cod_native_source_file_modified_low_impl(cod_native_SourceFile_borrow loan, uint64_t *result) {
  const source_file *file = selected_file(loan);
  if (!file) return COD_NATIVE_BOUNDARY_ERROR;
  *result = file->info.modified_low;
  return COD_NATIVE_OK;
}

cod_native_status cod_native_allocate_source_bytes_impl(cod_native_SourceRevision_borrow loan, uint64_t size,
                                                          uint64_t *result) {
  cod_source_revision *revision = selected_revision(loan);
  if (!revision || revision->backing != COD_SOURCE_UNACQUIRED) return COD_NATIVE_BOUNDARY_ERROR;
  if (size > (uint64_t)PTRDIFF_MAX) {
    *result = source_error_number((cod_source_error){COD_SOURCE_TOO_LARGE, 0});
    return COD_NATIVE_OK;
  }
  unsigned char *bytes = size ? malloc((size_t)size) : NULL;
  if (size && !bytes) {
    *result = source_error_number((cod_source_error){COD_SOURCE_NO_MEMORY, 0});
    return COD_NATIVE_OK;
  }
  revision->view.bytes = bytes;
  revision->view.size = (size_t)size;
  revision->backing = COD_SOURCE_OWNED;
  *result = 0;
  return COD_NATIVE_OK;
}

/* CoD checks seals before inspecting the size on this same live descriptor. */
cod_native_status cod_native_map_source_bytes_impl(cod_native_SourceFile_borrow input,
                                                   cod_native_SourceRevision_borrow target, uint64_t *result) {
  const source_file *file = selected_file(input);
  cod_source_revision *revision = selected_revision(target);
  if (!file || !revision || revision->backing != COD_SOURCE_UNACQUIRED) return COD_NATIVE_BOUNDARY_ERROR;
#if defined(__linux__)
  const size_t size = file->info.size;
  const unsigned char *bytes = NULL;
  if (size) {
    void *mapping = mmap(NULL, size, PROT_READ, MAP_PRIVATE, file->file.descriptor, 0);
    if (mapping == MAP_FAILED) {
      *result = errno;
      return COD_NATIVE_OK;
    }
    bytes = mapping;
  }
  revision->view.bytes = bytes;
  revision->view.size = size;
  revision->backing = COD_SOURCE_MAPPED;
  *result = 0;
  return COD_NATIVE_OK;
#else
  (void)result;
  return COD_NATIVE_BOUNDARY_ERROR;
#endif
}

cod_native_status cod_native_read_source_bytes_impl(cod_native_SourceFile_borrow input,
                                                      cod_native_SourceRevision_borrow target,
                                                      uint64_t offset, uint64_t *result) {
  source_file *file = selected_file(input);
  cod_source_revision *revision = selected_revision(target);
  if (!file || !revision || revision->backing != COD_SOURCE_OWNED || revision->line_storage.bytes ||
      offset >= revision->view.size) return COD_NATIVE_BOUNDARY_ERROR;
  unsigned char *buffer = (unsigned char *)revision->view.bytes;
  cod_source_error error = {COD_SOURCE_OK, 0};
  error.status = cod_source_file_read(file->file, buffer + offset, revision->view.size - offset,
                                      &file->received, &error.system_error);
  *result = error.status == COD_SOURCE_OK ? 0 : source_error_number(error);
  return COD_NATIVE_OK;
}

cod_native_status cod_native_source_file_received_impl(cod_native_SourceFile_borrow loan, uint64_t *result) {
  const source_file *file = selected_file(loan);
  if (!file) return COD_NATIVE_BOUNDARY_ERROR;
  *result = file->received;
  return COD_NATIVE_OK;
}

cod_native_status cod_native_source_changed_error_impl(cod_native_SourceFile_borrow loan, uint64_t *result) {
  if (!selected_file(loan)) return COD_NATIVE_BOUNDARY_ERROR;
  *result = source_error_number((cod_source_error){COD_SOURCE_CHANGED, 0});
  return COD_NATIVE_OK;
}

cod_native_status cod_native_publish_source_revision_impl(cod_native_SourceRevision_borrow loan, uint64_t *result) {
  cod_source_revision *revision = selected_revision(loan);
  if (!revision || !revision->line_storage.bytes || revision->view.lines) return COD_NATIVE_BOUNDARY_ERROR;
  revision->view.lines = (const cod_source_span *)revision->line_storage.bytes;
  revision->view.line_count = revision->line_storage.used / sizeof(cod_source_span);
  *result = 0;
  return COD_NATIVE_OK;
}

cod_native_status cod_native_source_index_allocate_impl(cod_native_SourceRevision_borrow pending, uint64_t count,
                                                       uint64_t *error) {
  cod_source_revision *source = selected_revision(pending);
  if (!source || source->backing == COD_SOURCE_UNACQUIRED || source->line_storage.bytes || !count)
    return COD_NATIVE_BOUNDARY_ERROR;
  cod_source_status status = count > (uint64_t)PTRDIFF_MAX ? COD_SOURCE_TOO_LARGE :
      cod_source_reserve_lines(source, (size_t)count);
  /* The callback receives a writable loan of initialized numeric rows. */
  if (status == COD_SOURCE_OK) memset(source->line_storage.bytes, 0, source->line_storage.used);
  *error = status == COD_SOURCE_OK ? 0 : source_error_number((cod_source_error){status, 0});
  return COD_NATIVE_OK;
}

void cod_native_SourceRevision_destroy_impl(uint64_t resource) {
  cod_source_release((cod_source_revision *)(uintptr_t)resource);
}
