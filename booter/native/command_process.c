#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE 1
#endif

#include "cod_providers.h"

#include "path_owner.h"
#include "provider_output.h"
#include "native/provider_text.h"
#include "toolchain_path.h"
#include "runtime/cod_lang_host_launch.h"
#include "runtime/cod_lang_runtime.h"

#include <errno.h>
#include <inttypes.h>
#include <spawn.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#if defined(__linux__)
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#endif

#include <llvm-c/Target.h>

extern char **environ;

_Static_assert(UINTPTR_MAX <= UINT64_MAX, "launcher handles require a pointer that fits in a handle word");

typedef struct {
    unsigned paths;
    char *values[COD_HOST_LAUNCH_FIELD_COUNT];
} hosted_selection;

typedef struct {
    uint64_t first, past;
} hosted_path_span;

static bool valid_hosted_path(const uint8_t *keys, uint64_t count, hosted_path_span span) {
    return keys && span.first < span.past && span.past <= count &&
        span.past - span.first < (uint64_t)PTRDIFF_MAX && keys[span.first] == '/' &&
        !memchr(keys + span.first, 0, (size_t)(span.past - span.first));
}

static void dispose_hosted_selection(hosted_selection *selection) {
    for (unsigned field = 0; field < COD_HOST_LAUNCH_FIELD_COUNT; ++field)
        free(selection->values[field]);
}

cod_native_status cod_native_stage_host_launch_impl(cod_native_HostLaunchCapture_borrow loan,
    cod_native_stage_host_launch_view1 keys, uint64_t first, uint64_t past,
    uint64_t project_first, uint64_t project_past, uint64_t paths, uint64_t *result) {
    if (!loan.owner || loan.payload != loan.owner || (uint64_t)(uintptr_t)loan.owner != loan.owner ||
        !paths || (paths & ~(uint64_t)COD_HOST_LAUNCH_METADATA)) return COD_NATIVE_BOUNDARY_ERROR;
    hosted_selection *selected = (hosted_selection *)(uintptr_t)loan.owner;
    if (selected->paths) return COD_NATIVE_BOUNDARY_ERROR;
    const uint8_t *key_bytes = cod_native_stage_host_launch_view1_data(keys);
    hosted_path_span spans[COD_HOST_LAUNCH_FIELD_COUNT] = {0};
    if (paths & (COD_HOST_ENTRY_MODULE_PATH | COD_HOST_ENTRY_MODULE_DIR)) {
        const hosted_path_span entry = {first, past};
        if (!valid_hosted_path(key_bytes, keys.count, entry)) return COD_NATIVE_BOUNDARY_ERROR;
        if (paths & COD_HOST_ENTRY_MODULE_PATH) spans[COD_HOST_LAUNCH_ENTRY] = entry;
        if (paths & COD_HOST_ENTRY_MODULE_DIR) {
            uint64_t parent = past;
            while (key_bytes[parent - 1] != '/') --parent;
            if (parent > first + 1) --parent;
            spans[COD_HOST_LAUNCH_ENTRY_DIR] = (hosted_path_span){first, parent};
        }
    }
    if (project_first || project_past) {
        const hosted_path_span project = {project_first, project_past};
        if (!(paths & COD_HOST_PROJECT_ROOT) || !valid_hosted_path(key_bytes, keys.count, project))
            return COD_NATIVE_BOUNDARY_ERROR;
        spans[COD_HOST_LAUNCH_PROJECT] = project;
    }
    hosted_selection prepared = {.paths = (unsigned)paths};
    for (unsigned field = 0; field < COD_HOST_LAUNCH_FIELD_COUNT; ++field) {
        const hosted_path_span span = spans[field];
        if (span.first == span.past) continue;
        const size_t length = (size_t)(span.past - span.first);
        char *value = malloc(length + 1);
        if (!value) {
            dispose_hosted_selection(&prepared);
            *result = ENOMEM;
            return COD_NATIVE_OK;
        }
        memcpy(value, key_bytes + span.first, length);
        value[length] = 0;
        prepared.values[field] = value;
    }
    *selected = prepared;
    *result = 0;
    return COD_NATIVE_OK;
}

static char *staged_path(const char *directory, const char *name) {
    const size_t length = strlen(directory);
    const size_t suffix = strlen(name) + 2;
    if (length > SIZE_MAX - suffix) {
        errno = EOVERFLOW;
        return NULL;
    }
    char *path = malloc(length + suffix);
    if (path) snprintf(path, length + suffix, "%s/%s", directory, name);
    return path;
}

static int wait_for_child(pid_t child) {
    int status;
    while (waitpid(child, &status, 0) < 0) {
        if (errno == EINTR) continue;
        perror("cod-booter: wait for child");
        return 70;
    }
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
    return 70;
}

static int child_status(const char *file, const char **arguments, bool search_path) {
    pid_t child;
    const int error = search_path ?
        posix_spawnp(&child, file, NULL, NULL, (char *const *)arguments, environ) :
        posix_spawn(&child, file, NULL, NULL, (char *const *)arguments, environ);
    if (error) {
        fprintf(stderr, "cod-booter: could not start %s: %s\n", file, strerror(error));
        return 70;
    }
    return wait_for_child(child);
}

#if defined(__linux__)
static bool write_launch_bytes(int fd, const void *bytes, size_t size) {
    const uint8_t *cursor = bytes;
    while (size) {
        const ssize_t sent = write(fd, cursor, size);
        if (sent < 0 && errno == EINTR) continue;
        if (sent <= 0) return false;
        cursor += sent;
        size -= (size_t)sent;
    }
    return true;
}

static int make_launch_receipt(const hosted_selection *selection) {
    char *launcher = NULL;
    if (selection->paths & COD_HOST_LAUNCHER_EXECUTABLE) {
        launcher = cod_lang_host_executable_path();
        if (!launcher) return -1;
    }
    const char *values[COD_HOST_LAUNCH_FIELD_COUNT];
    cod_host_launch_record record = {.signature = COD_HOST_LAUNCH_SIGNATURE, .paths = selection->paths};
    for (unsigned field = 0; field < COD_HOST_LAUNCH_FIELD_COUNT; ++field) {
        values[field] = field == COD_HOST_LAUNCHER_IMAGE ? launcher : selection->values[field];
        if (values[field]) record.sizes[field] = strlen(values[field]);
    }
    int fd = memfd_create("cod hosted launch", MFD_CLOEXEC | MFD_ALLOW_SEALING);
    if (fd >= 0 && fd < 3) {
        const int moved = fcntl(fd, F_DUPFD_CLOEXEC, 3);
        const int error = errno;
        close(fd);
        fd = moved;
        errno = error;
    }
    if (fd >= 0) {
        bool written = write_launch_bytes(fd, &record, sizeof(record));
        for (unsigned field = 0; written && field < COD_HOST_LAUNCH_FIELD_COUNT; ++field)
            written = write_launch_bytes(fd, values[field], (size_t)record.sizes[field]);
        if (!written || fcntl(fd, F_ADD_SEALS, COD_HOST_LAUNCH_SEALS) < 0) {
            const int error = errno;
            close(fd);
            fd = -1;
            errno = error;
        }
    }
    free(launcher);
    return fd;
}

static char **launch_environment(char *locator) {
    const char prefix[] = COD_HOST_LAUNCH_LOCATOR "=";
    size_t size = 0;
    while (environ[size]) {
        if (size >= SIZE_MAX / sizeof(char *) - 2) {
            errno = EOVERFLOW;
            return NULL;
        }
        ++size;
    }
    char **environment = malloc((size + 2) * sizeof(*environment));
    if (!environment) return NULL;
    size_t kept = 0;
    for (size_t index = 0; index < size; ++index)
        if (strncmp(environ[index], prefix, sizeof(prefix) - 1) != 0)
            environment[kept++] = environ[index];
    environment[kept++] = locator;
    environment[kept] = NULL;
    return environment;
}

static void stamp_launch_pid(char *digits) {
    uint32_t pid = (uint32_t)getpid();
    for (size_t i = COD_HOST_LAUNCH_PID_DIGITS; i > 0; --i) {
        digits[i - 1] = "0123456789abcdef"[pid & 15];
        pid >>= 4;
    }
}

static int launch_with_metadata(const char *image, const char **arguments, const hosted_selection *selection) {
    int fd = make_launch_receipt(selection);
    if (fd < 0) {
        perror("cod-booter: prepare launch metadata");
        return 70;
    }
    char marker[sizeof(COD_HOST_LAUNCH_LOCATOR) + COD_HOST_LAUNCH_LOCATOR_SIZE + 1];
    struct stat info;
    char **environment = NULL;
    if (!fstat(fd, &info) &&
        snprintf(marker, sizeof(marker), "%s=%08x:%016" PRIx64 ":%016" PRIx64 ":%08x",
            COD_HOST_LAUNCH_LOCATOR, (unsigned)fd, (uint64_t)info.st_dev, (uint64_t)info.st_ino, 0u) ==
            (int)sizeof(marker) - 1)
        environment = launch_environment(marker);
    if (!environment) {
        perror("cod-booter: prepare launch metadata locator");
        close(fd);
        return 70;
    }
    char *pid_digits = marker + sizeof(marker) - 1 - COD_HOST_LAUNCH_PID_DIGITS;
    const pid_t child = fork();
    if (!child) {
        stamp_launch_pid(pid_digits);
        if (fcntl(fd, F_SETFD, 0) >= 0) execve(image, (char *const *)arguments, environment);
        const char failure[] = "cod-booter: could not start hosted command with launch metadata\n";
        (void)write(STDERR_FILENO, failure, sizeof(failure) - 1);
        _exit(70);
    }
    if (child < 0) perror("cod-booter: fork hosted command");
    close(fd);
    free(environment);
    return child < 0 ? 70 : wait_for_child(child);
}
#endif

static int start_image(const char *image, const char **arguments, const hosted_selection *selection) {
    if (!selection->paths) return child_status(image, arguments, false);
#if defined(__linux__)
    return launch_with_metadata(image, arguments, selection);
#else
    fputs("cod-booter: hosted launch metadata is unavailable on this host\n", stderr);
    return 70;
#endif
}

static int link_image(const char *dir, const char *bitcode, const char *providers,
                      const char *image, const char *native_input) {
    const char *selected_runtime = getenv("COD_RUNTIME_ARCHIVE");
    char *runtime = selected_runtime && *selected_runtime ?
        realpath(selected_runtime, NULL) : cod_booter_toolchain_path("lib/libcod-runtime.a", true);
    if (!runtime) {
        perror("cod-booter: locate the host runtime");
        return 70;
    }
    char *native = native_input ? realpath(native_input, NULL) : NULL;
    if (native_input && !native) {
        fprintf(stderr, "cod-booter: cannot open native input %s: %s\n", native_input, strerror(errno));
        free(runtime);
        return 70;
    }
    const char *cc = getenv("CC");
    char *bundled_clang = NULL;
    if (!cc || !*cc) {
        bundled_clang = cod_booter_toolchain_path("clang", false);
        cc = bundled_clang && access(bundled_clang, X_OK) == 0 ? bundled_clang : "clang";
    }
    const char *link[] = {cc, "-O1", "-I", dir, bitcode, providers, "-o", image,
                          native ? native : runtime, native ? runtime : NULL, NULL};
    const int linked = child_status(cc, link, true);
    free(bundled_clang);
    free(native);
    free(runtime);
    return linked;
}

typedef struct {
    char *directory;
    char *bitcode;
    char *header;
    char *providers;
    char *image;
} run_directory;

typedef struct {
    size_t count;
    size_t used;
    const char **items;
} child_arguments;

static int discard_run_directory(run_directory *stage) {
    char *paths[] = {stage->image, stage->providers, stage->header, stage->bitcode};
    for (size_t index = 0; index < sizeof(paths) / sizeof(paths[0]); ++index) {
        if (paths[index]) {
            unlink(paths[index]);
            free(paths[index]);
        }
    }
    int status = 0;
    if (stage->directory && rmdir(stage->directory) < 0) {
        perror("cod-booter: remove private run directory");
        status = 70;
    }
    free(stage->directory);
    *stage = (run_directory){0};
    return status;
}

static run_directory *selected_stage(cod_native_RunDirectory_borrow loan) {
    return loan.payload && loan.payload == loan.owner ? (run_directory *)(uintptr_t)loan.payload : NULL;
}

static child_arguments *selected_arguments(cod_native_ChildArguments_borrow loan) {
    return loan.payload && loan.payload == loan.owner ? (child_arguments *)(uintptr_t)loan.payload : NULL;
}

cod_native_status cod_native_RunDirectory_construct_impl(uint64_t *resource, cod_native_RunDirectory_failure *failure) {
    run_directory *stage = calloc(1, sizeof(*stage));
    const char *temp = getenv("TMPDIR");
    if (!temp || temp[0] != '/') temp = "/tmp";
    if (stage) stage->directory = staged_path(temp, "cod-booter.XXXXXX");
    if (!stage || !stage->directory || !mkdtemp(stage->directory)) {
        failure->os_error = (uint64_t)errno;
        perror("cod-booter: create private run directory");
        if (stage) free(stage->directory);
        free(stage);
        return COD_NATIVE_FAILURE;
    }
    stage->bitcode = staged_path(stage->directory, "command.bc");
    stage->header = staged_path(stage->directory, COD_PROVIDER_HEADER_NAME);
    stage->providers = staged_path(stage->directory, COD_PROVIDER_STUBS_NAME);
    stage->image = staged_path(stage->directory, "command");
    if (!stage->bitcode || !stage->header || !stage->providers || !stage->image) {
        failure->os_error = (uint64_t)errno;
        fputs("cod-booter: could not allocate staging paths\n", stderr);
        discard_run_directory(stage);
        free(stage);
        return COD_NATIVE_FAILURE;
    }
    *resource = (uint64_t)(uintptr_t)stage;
    return COD_NATIVE_OK;
}

void cod_native_RunDirectory_destroy_impl(uint64_t resource) {
    run_directory *stage = (run_directory *)(uintptr_t)resource;
    discard_run_directory(stage);
    free(stage);
}

cod_native_status cod_native_HostLaunchCapture_construct_impl(uint64_t *resource,
    cod_native_HostLaunchCapture_failure *failure) {
    hosted_selection *selected = calloc(1, sizeof(*selected));
    if (!selected) {
        failure->os_error = ENOMEM;
        return COD_NATIVE_FAILURE;
    }
    *resource = (uint64_t)(uintptr_t)selected;
    return COD_NATIVE_OK;
}

void cod_native_HostLaunchCapture_destroy_impl(uint64_t resource) {
    hosted_selection *selected = (hosted_selection *)(uintptr_t)resource;
    dispose_hosted_selection(selected);
    free(selected);
}

cod_native_status cod_native_ChildArguments_construct_impl(uint64_t count, uint64_t *resource,
    cod_native_ChildArguments_failure *failure) {
    if (!count || count >= SIZE_MAX / sizeof(const char *)) {
        failure->os_error = EOVERFLOW;
        fputs("cod-booter: too many application arguments\n", stderr);
        return COD_NATIVE_FAILURE;
    }
    child_arguments *arguments = calloc(1, sizeof(*arguments));
    if (arguments) arguments->items = calloc((size_t)count + 1, sizeof(*arguments->items));
    if (!arguments || !arguments->items) {
        failure->os_error = ENOMEM;
        perror("cod-booter: prepare application arguments");
        free(arguments);
        return COD_NATIVE_FAILURE;
    }
    arguments->count = (size_t)count;
    *resource = (uint64_t)(uintptr_t)arguments;
    return COD_NATIVE_OK;
}

void cod_native_ChildArguments_destroy_impl(uint64_t resource) {
    child_arguments *arguments = (child_arguments *)(uintptr_t)resource;
    for (size_t index = 0; index < arguments->used; ++index)
        free((void *)arguments->items[index]);
    free(arguments->items);
    free(arguments);
}

cod_native_status cod_native_command_message_impl(const char *message) {
    fputs(message, stderr);
    return COD_NATIVE_OK;
}

cod_native_status cod_native_prepare_native_target_impl(uint8_t assembly, COD_BOOL *result) {
    *result = !(LLVMInitializeNativeTarget() || (assembly && LLVMInitializeNativeAsmPrinter()));
    return COD_NATIVE_OK;
}

cod_native_status cod_native_run_paths_impl(cod_native_RunDirectory_borrow stage_loan,
    cod_native_PathOwner_borrow directory, cod_native_PathOwner_borrow bitcode, COD_BOOL *result) {
    run_directory *stage = selected_stage(stage_loan);
    if (!stage || !stage->directory) return COD_NATIVE_BOUNDARY_ERROR;
    *result = cod_booter_copy_written_path(cod_booter_path_destination(directory), stage->directory) &&
        cod_booter_copy_written_path(cod_booter_path_destination(bitcode), stage->bitcode);
    if (!*result) fputs("cod-booter: could not allocate staging paths\n", stderr);
    return COD_NATIVE_OK;
}

cod_native_status cod_native_link_run_image_impl(cod_native_RunDirectory_borrow loan,
    const char *native_input, uint8_t has_native_input, int32_t *result) {
    run_directory *stage = selected_stage(loan);
    if (!stage || !stage->directory) return COD_NATIVE_BOUNDARY_ERROR;
    *result = link_image(stage->directory, stage->bitcode, stage->providers, stage->image,
        has_native_input ? native_input : NULL);
    return COD_NATIVE_OK;
}

cod_native_status cod_native_append_child_argument_impl(cod_native_ChildArguments_borrow loan,
    const char *text, COD_BOOL *result) {
    child_arguments *arguments = selected_arguments(loan);
    if (!arguments || arguments->used == arguments->count || !text) return COD_NATIVE_BOUNDARY_ERROR;
    char *copy = strdup(text);
    *result = copy != NULL;
    if (copy) arguments->items[arguments->used++] = copy;
    else perror("cod-booter: prepare application arguments");
    return COD_NATIVE_OK;
}

cod_native_status cod_native_launch_run_image_impl(cod_native_RunDirectory_borrow stage_loan,
    cod_native_ChildArguments_borrow arguments_loan, cod_native_HostLaunchCapture_borrow capture, int32_t *result) {
    run_directory *stage = selected_stage(stage_loan);
    child_arguments *arguments = selected_arguments(arguments_loan);
    if (!stage || !stage->directory || !arguments || arguments->used != arguments->count ||
        !capture.payload || capture.payload != capture.owner) return COD_NATIVE_BOUNDARY_ERROR;
    *result = start_image(stage->image, arguments->items, (const hosted_selection *)(uintptr_t)capture.payload);
    return COD_NATIVE_OK;
}

cod_native_status cod_native_clean_run_directory_impl(cod_native_RunDirectory_borrow loan, int32_t *result) {
    run_directory *stage = selected_stage(loan);
    if (!stage) return COD_NATIVE_BOUNDARY_ERROR;
    *result = discard_run_directory(stage);
    return COD_NATIVE_OK;
}
