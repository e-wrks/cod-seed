#ifndef COD_LANG_HOST_LAUNCH_H
#define COD_LANG_HOST_LAUNCH_H

#include <stdint.h>

/* Private Linux launcher-to-image receipt. It is not an application input
   convention. A live sealed descriptor must match the exec-only locator. */
#define COD_HOST_LAUNCH_LOCATOR "COD_BOOTER_PRIVATE_LAUNCH"
#define COD_HOST_LAUNCH_SIGNATURE UINT64_C(0x434f444c41554e02)
#define COD_HOST_LAUNCH_PID_DIGITS 8
#define COD_HOST_LAUNCH_LOCATOR_SIZE (8 + 1 + 16 + 1 + 16 + 1 + COD_HOST_LAUNCH_PID_DIGITS)

enum cod_host_launch_field {
    COD_HOST_LAUNCH_ENTRY,
    COD_HOST_LAUNCHER_IMAGE,
    COD_HOST_LAUNCH_ENTRY_DIR,
    COD_HOST_LAUNCH_PROJECT,
    COD_HOST_LAUNCH_FIELD_COUNT,
};

static inline unsigned cod_host_launch_selector(unsigned field) {
    return 4u << field;
}

typedef struct {
    uint64_t signature;
    uint64_t paths;
    uint64_t sizes[COD_HOST_LAUNCH_FIELD_COUNT];
} cod_host_launch_record;

#if defined(__linux__)
#define COD_HOST_LAUNCH_SEALS (F_SEAL_WRITE | F_SEAL_GROW | F_SEAL_SHRINK | F_SEAL_SEAL)
#endif

#endif
