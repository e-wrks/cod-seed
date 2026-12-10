/* The bundled path module uses the generated C provider boundary.
   Keep the runtime's private parameter types in step with PathPrimitives.cod. */
typedef struct cod_native_HostPathLookup_borrow {
    uint64_t payload;
    uint64_t owner;
} cod_native_HostPathLookup_borrow;

typedef struct cod_native_HostPathLookup_failure {
    uint64_t os_error;
} cod_native_HostPathLookup_failure;

typedef struct cod_native_host_path_realpath_view1 {
    const uint8_t *native_base;
    uint64_t count;
    void *owner;
    uint64_t offset;
    uint64_t storage;
} cod_native_host_path_realpath_view1;

typedef struct cod_native_host_path_copy_view1 {
    uint8_t *native_base;
    uint64_t count;
    void *owner;
    uint64_t offset;
    uint64_t storage;
} cod_native_host_path_copy_view1;

typedef struct cod_native_host_path_begin_view1 {
    const uint8_t *native_base;
    uint64_t count;
    void *owner;
    uint64_t offset;
    uint64_t storage;
} cod_native_host_path_begin_view1;

typedef struct cod_native_host_path_probe_view1 {
    const uint8_t *native_base;
    uint64_t count;
    void *owner;
    uint64_t offset;
    uint64_t storage;
} cod_native_host_path_probe_view1;

enum {
    COD_PATH_NATIVE_OK = 0,
    COD_PATH_NATIVE_FAILURE = 1,
};

enum {
    COD_PATH_STORAGE_DIRECT = 0,
    COD_PATH_STORAGE_REGION = 1,
    COD_PATH_STORAGE_LEXICAL = 2,
};

enum {
    COD_PATH_RESOLVED = 0,
    COD_PATH_FAILED = 1,
    COD_PATH_NO_MEMORY = 2,
    COD_PATH_SYMLINK = 3,
    COD_PATH_PARENT_CROSSING = 4,
    COD_PATH_OTHER_MOUNT = 5,
};

struct cod_host_path_lookup {
    char *bytes;
    size_t count;
#if defined(STATX_MNT_ID)
    int anchor, current, pending;
    struct statx anchor_location;
#endif
};

static struct cod_host_path_lookup *host_path_lookup(cod_native_HostPathLookup_borrow loan) {
    return (struct cod_host_path_lookup *)(uintptr_t)loan.payload;
}

uint32_t cod_native_HostPathLookup_construct_impl(uint64_t *resource, cod_native_HostPathLookup_failure *error) {
    struct cod_host_path_lookup *lookup = calloc(1, sizeof(*lookup));
    if (!lookup) {
        error->os_error = ENOMEM;
        return COD_PATH_NATIVE_FAILURE;
    }
#if defined(STATX_MNT_ID)
    lookup->anchor = lookup->current = lookup->pending = -1;
#endif
    *resource = (uintptr_t)lookup;
    return COD_PATH_NATIVE_OK;
}

void cod_native_HostPathLookup_destroy_impl(uint64_t resource) {
    struct cod_host_path_lookup *lookup = (struct cod_host_path_lookup *)(uintptr_t)resource;
#if defined(STATX_MNT_ID)
    if (lookup->pending >= 0) close(lookup->pending);
    if (lookup->current >= 0) close(lookup->current);
    if (lookup->anchor >= 0) close(lookup->anchor);
#endif
    free(lookup->bytes);
    free(lookup);
}

static const uint8_t *host_path_data(const uint8_t *base, uint64_t count, void *owner,
                                    uint64_t offset, uint64_t storage) {
    switch (storage) {
    case COD_PATH_STORAGE_DIRECT: return base;
    case COD_PATH_STORAGE_REGION: return cod_lang_region_address(owner, offset, count);
    case COD_PATH_STORAGE_LEXICAL: return cod_lang_lexical_span_address(owner, offset, count);
    default: return NULL;
    }
}

#if defined(STATX_MNT_ID)
static uint8_t host_path_error(void) {
    return errno == ENOMEM ? COD_PATH_NO_MEMORY : COD_PATH_FAILED;
}

static uint8_t host_path_observe_location(int fd, struct statx *location) {
    const unsigned int mask = STATX_MNT_ID | STATX_INO;
    if (statx(fd, "", AT_EMPTY_PATH, mask, location) != 0)
        return host_path_error();
    return (location->stx_mask & mask) == mask ? COD_PATH_RESOLVED : COD_PATH_FAILED;
}

static bool host_path_same_location(const struct statx *first, const struct statx *second) {
    return first->stx_mnt_id == second->stx_mnt_id && first->stx_ino == second->stx_ino &&
           first->stx_dev_major == second->stx_dev_major && first->stx_dev_minor == second->stx_dev_minor;
}

static void host_path_replace_fd(int *slot, int fd) {
    if (*slot >= 0) close(*slot);
    *slot = fd;
}

static uint8_t host_path_read_link_at(struct cod_host_path_lookup *lookup, int fd, const char *link) {
    char *bytes = NULL;
    for (size_t capacity = 256; capacity <= (size_t)SSIZE_MAX; capacity *= 2) {
        char *next = realloc(bytes, capacity);
        if (!next) {
            free(bytes);
            return COD_PATH_NO_MEMORY;
        }
        bytes = next;
        const ssize_t count = readlinkat(fd, link, bytes, capacity);
        if (count < 0) {
            const uint8_t status = host_path_error();
            free(bytes);
            return status;
        }
        if ((size_t)count < capacity) {
            if (count == 0 || !cod_utf8_valid((const uint8_t *)bytes, (size_t)count)) {
                free(bytes);
                return COD_PATH_FAILED;
            }
            free(lookup->bytes);
            lookup->bytes = bytes;
            lookup->count = (size_t)count;
            return COD_PATH_RESOLVED;
        }
    }
    free(bytes);
    return COD_PATH_FAILED;
}

static uint8_t host_path_descriptor_name(struct cod_host_path_lookup *lookup, int fd) {
    char path[64];
    const int length = snprintf(path, sizeof(path), "/proc/self/fd/%d", fd);
    if (length < 0 || (size_t)length >= sizeof(path)) return COD_PATH_FAILED;
    const uint8_t status = host_path_read_link_at(lookup, AT_FDCWD, path);
    if (status == COD_PATH_RESOLVED && lookup->bytes[0] != '/') return COD_PATH_FAILED;
    return status;
}
#endif

uint32_t cod_native_host_path_begin_impl(
    cod_native_HostPathLookup_borrow loan, cod_native_host_path_begin_view1 root, uint8_t *status) {
    *status = COD_PATH_FAILED;
#if defined(STATX_MNT_ID)
    const uint8_t *input = host_path_data(root.native_base, root.count, root.owner, root.offset, root.storage);
    if (!input || root.count < 2 || root.count > SIZE_MAX || input[0] != '/' ||
        input[root.count - 1] || memchr(input, 0, root.count - 1) ||
        !cod_utf8_valid(input, root.count - 1))
        return COD_PATH_NATIVE_OK;
    int anchor = open((const char *)input, O_PATH | O_DIRECTORY | O_CLOEXEC);
    if (anchor < 0) {
        *status = host_path_error();
        return COD_PATH_NATIVE_OK;
    }
    struct statx location;
    *status = host_path_observe_location(anchor, &location);
    int current = -1;
    if (*status == COD_PATH_RESOLVED) {
        current = fcntl(anchor, F_DUPFD_CLOEXEC, 0);
        if (current < 0) *status = host_path_error();
    }
    if (*status != COD_PATH_RESOLVED) {
        close(anchor);
        return COD_PATH_NATIVE_OK;
    }
    struct cod_host_path_lookup *lookup = host_path_lookup(loan);
    host_path_replace_fd(&lookup->anchor, anchor);
    host_path_replace_fd(&lookup->current, current);
    host_path_replace_fd(&lookup->pending, -1);
    lookup->anchor_location = location;
#else
    (void)loan;
    (void)root;
#endif
    return COD_PATH_NATIVE_OK;
}

uint32_t cod_native_host_path_probe_impl(
    cod_native_HostPathLookup_borrow loan, cod_native_host_path_probe_view1 name, uint64_t used, uint8_t *status) {
    *status = COD_PATH_FAILED;
#if defined(STATX_MNT_ID)
    struct cod_host_path_lookup *lookup = host_path_lookup(loan);
    const uint8_t *input = host_path_data(name.native_base, name.count, name.owner, name.offset, name.storage);
    if (!input || used == 0 || used >= name.count || used > SIZE_MAX || input[used] ||
        memchr(input, 0, used) || memchr(input, '/', used) || !cod_utf8_valid(input, used))
        return COD_PATH_NATIVE_OK;
    int fd = openat(lookup->current, (const char *)input, O_PATH | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        *status = host_path_error();
        return COD_PATH_NATIVE_OK;
    }
    struct stat info;
    if (fstat(fd, &info) != 0) {
        *status = host_path_error();
        close(fd);
        return COD_PATH_NATIVE_OK;
    }
    host_path_replace_fd(&lookup->pending, fd);
    *status = S_ISLNK(info.st_mode) ? COD_PATH_SYMLINK : COD_PATH_RESOLVED;
#else
    (void)loan;
    (void)name;
    (void)used;
#endif
    return COD_PATH_NATIVE_OK;
}

uint32_t cod_native_host_path_parent_impl(cod_native_HostPathLookup_borrow loan, uint8_t *status) {
    *status = COD_PATH_FAILED;
#if defined(STATX_MNT_ID)
    struct cod_host_path_lookup *lookup = host_path_lookup(loan);
    int fd = openat(lookup->current, "..", O_PATH | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) {
        *status = host_path_error();
        return COD_PATH_NATIVE_OK;
    }
    struct statx location;
    *status = host_path_observe_location(lookup->current, &location);
    if (*status == COD_PATH_RESOLVED && host_path_same_location(&location, &lookup->anchor_location)) {
        *status = host_path_observe_location(fd, &location);
        if (*status == COD_PATH_RESOLVED && !host_path_same_location(&location, &lookup->anchor_location))
            *status = COD_PATH_PARENT_CROSSING;
    }
    if (*status == COD_PATH_RESOLVED || *status == COD_PATH_PARENT_CROSSING)
        host_path_replace_fd(&lookup->pending, fd);
    else
        close(fd);
#else
    (void)loan;
#endif
    return COD_PATH_NATIVE_OK;
}

uint32_t cod_native_host_path_enter_impl(cod_native_HostPathLookup_borrow loan, uint8_t *status) {
    *status = COD_PATH_FAILED;
#if defined(STATX_MNT_ID)
    struct cod_host_path_lookup *lookup = host_path_lookup(loan);
    if (lookup->pending >= 0) {
        host_path_replace_fd(&lookup->current, lookup->pending);
        lookup->pending = -1;
        *status = COD_PATH_RESOLVED;
    }
#else
    (void)loan;
#endif
    return COD_PATH_NATIVE_OK;
}

uint32_t cod_native_host_path_read_link_impl(cod_native_HostPathLookup_borrow loan, uint8_t *status) {
#if defined(STATX_MNT_ID)
    struct cod_host_path_lookup *lookup = host_path_lookup(loan);
    *status = host_path_read_link_at(lookup, lookup->pending, "");
#else
    (void)loan;
    *status = COD_PATH_FAILED;
#endif
    return COD_PATH_NATIVE_OK;
}

uint32_t cod_native_host_path_namespace_root_impl(cod_native_HostPathLookup_borrow loan, uint8_t *status) {
#if defined(STATX_MNT_ID)
    int fd = open("/", O_PATH | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) {
        *status = host_path_error();
    } else {
        host_path_replace_fd(&host_path_lookup(loan)->current, fd);
        *status = COD_PATH_RESOLVED;
    }
#else
    (void)loan;
    *status = COD_PATH_FAILED;
#endif
    return COD_PATH_NATIVE_OK;
}

uint32_t cod_native_host_path_finish_impl(cod_native_HostPathLookup_borrow loan, uint8_t directory, uint8_t *status) {
    *status = COD_PATH_FAILED;
#if defined(STATX_MNT_ID)
    struct cod_host_path_lookup *lookup = host_path_lookup(loan);
    struct stat info;
    if (fstat(lookup->current, &info) != 0) {
        *status = host_path_error();
        return COD_PATH_NATIVE_OK;
    }
    if ((directory && !S_ISDIR(info.st_mode)) || info.st_nlink == 0)
        return COD_PATH_NATIVE_OK;
    *status = host_path_descriptor_name(lookup, lookup->current);
#else
    (void)loan;
    (void)directory;
#endif
    return COD_PATH_NATIVE_OK;
}

uint32_t cod_native_host_path_read_anchor_impl(cod_native_HostPathLookup_borrow loan, uint8_t *status) {
#if defined(STATX_MNT_ID)
    struct cod_host_path_lookup *lookup = host_path_lookup(loan);
    struct statx location;
    *status = host_path_observe_location(lookup->current, &location);
    if (*status == COD_PATH_RESOLVED) {
        if (location.stx_mnt_id != lookup->anchor_location.stx_mnt_id)
            *status = COD_PATH_OTHER_MOUNT;
        else
            *status = host_path_descriptor_name(lookup, lookup->anchor);
    }
#else
    (void)loan;
    *status = COD_PATH_FAILED;
#endif
    return COD_PATH_NATIVE_OK;
}

int cod_lang_host_path_resolve(const char *path, size_t length, char **resolved, size_t *resolved_length) {
#if defined(__unix__) || defined(__APPLE__)
    if (!cod_utf8_valid((const uint8_t *)path, length)) return EILSEQ;
    char *canonical = realpath(path, NULL);
    if (!canonical) return errno;
    const size_t count = strlen(canonical);
    if (!cod_utf8_valid((const uint8_t *)canonical, count)) {
        free(canonical);
        return EILSEQ;
    }
    *resolved = canonical;
    *resolved_length = count;
    return 0;
#else
    (void)path;
    (void)length;
    (void)resolved;
    (void)resolved_length;
    return ENOSYS;
#endif
}

uint32_t cod_native_host_path_realpath_impl(
    cod_native_HostPathLookup_borrow loan, cod_native_host_path_realpath_view1 path, uint8_t *status) {
    const uint8_t *input = host_path_data(path.native_base, path.count, path.owner, path.offset, path.storage);
    if (!input || path.count < 2 || path.count > SIZE_MAX || input[0] != '/' ||
        input[path.count - 1] || memchr(input, 0, path.count - 1)) {
        *status = COD_PATH_FAILED;
        return COD_PATH_NATIVE_OK;
    }
    char *canonical;
    size_t count;
    const int error = cod_lang_host_path_resolve((const char *)input, path.count - 1, &canonical, &count);
    if (error) {
        *status = error == ENOMEM ? COD_PATH_NO_MEMORY : COD_PATH_FAILED;
        return COD_PATH_NATIVE_OK;
    }
    struct cod_host_path_lookup *lookup = host_path_lookup(loan);
    free(lookup->bytes);
    lookup->bytes = canonical;
    lookup->count = count;
    *status = COD_PATH_RESOLVED;
    return COD_PATH_NATIVE_OK;
}

uint32_t cod_native_host_path_size_impl(cod_native_HostPathLookup_borrow loan, uint64_t *value) {
    *value = host_path_lookup(loan)->count;
    return COD_PATH_NATIVE_OK;
}

uint32_t cod_native_host_path_copy_impl(
    cod_native_HostPathLookup_borrow loan, cod_native_host_path_copy_view1 output, uint8_t *status) {
    const struct cod_host_path_lookup *lookup = host_path_lookup(loan);
    uint8_t *destination = (uint8_t *)host_path_data(output.native_base, output.count, output.owner,
                                                   output.offset, output.storage);
    if (!lookup->bytes || !destination || output.count != lookup->count) {
        *status = COD_PATH_FAILED;
    } else {
        memcpy(destination, lookup->bytes, lookup->count);
        *status = COD_PATH_RESOLVED;
    }
    return COD_PATH_NATIVE_OK;
}
