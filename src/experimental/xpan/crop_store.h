#ifndef R5_CROP_STORE_H
#define R5_CROP_STORE_H
#include <stdint.h>
#include "../../r5_221/canon_names.h"
/* Opt-in --crop-ratio camera: the presets after power-off, in B:/RMOD.CFG on the SD card (512 bytes).
 *
 * Worker task (sound_worker.c, every 20 ms), never Canon's GUI task. LOAD from 1 s after the worker starts, as soon as
 * Canon's screens are there, the card is mounted and the camera is idle. Without a valid file then, it looks once more
 * after 5 s, and only that second look may settle for the defaults. No change is taken before the load. On the camera,
 * 24 December 2026, a load after 5 s looked like a lost preset: XPan was on the screen until then. The mount check is
 * the one the screenshot and the first card test (handoff.S) made on the camera. SAVE two seconds after the last
 * change, when the camera is idle: remove, create, one 512-byte write, close, flush. A file that can't be read or isn't
 * exactly ours counts as none. A power-off between remove and write loses only the presets: the next start has the defaults.
 * After a failed save the next change tries again, so a locked or full card isn't written to over and over.
 *
 * Idle: the boot checks passed, no recording, no photo in work, no develop, no screenshot in progress. The file calls
 * are the ones the screenshot already makes on the camera (hw_jpeg_inject.h). Canon's read needs a buffer outside the
 * cache, or it stops the camera with Err 70: the read goes through the buffer's uncached alias, as there.
 *
 * Nothing is written to a Canon setting, flash or NVRAM. */
#define CROP_STORE_PATH "B:/RMOD.CFG"
#define CROP_STORE_DRIVE "B:/"
#define CROP_STORE_FIO_MOUNT CANON_FIO_MOUNT_CHECK /* = CAPTURE_FIO_MOUNT (combo_capture.h) */
#define CROP_STORE_BYTES 512u
#define CROP_STORE_MAGIC UINT32_C(0x444f4d52) /* "RMOD" */
#define CROP_STORE_VERSION 2u /* 1: one ratio, test builds only */
#define CROP_STORE_AT 2u      /* first word of struct crop_settings; the last word of the file is the sum */
#define CROP_STORE_EARLY_TICKS 50u
#define CROP_STORE_EARLY_EVERY 8u /* ticks between two looks at the card, a power of two */
#define CROP_STORE_BOOT_TICKS 250u
#define CROP_STORE_QUIET_TICKS 100u

struct crop_store_api {
    uint32_t (*idle)(void);
    uint32_t (*screens)(void); /* Canon's GUI and the button's pictures are there */
    int32_t (*mount)(const char *drive); /* 1: mounted */
    int32_t (*open)(const char *path, uint32_t mode);
    void *(*uncached)(void *buffer, uint32_t bytes);
    int32_t (*read_file)(int32_t fd, void *buffer, uint32_t bytes);
    int32_t (*close)(int32_t fd);
    int32_t (*remove)(const char *path);
    int32_t (*create)(const char *path);
    int32_t (*map)(uint32_t out[2], uint32_t vaddr, uint32_t bytes, uint32_t op, uint32_t mode);
    int32_t (*write64)(int32_t fd, uint32_t unused, uint32_t lo, uint32_t hi, uint32_t bytes);
    int32_t (*unmap)(uint32_t vaddr, uint32_t bytes, uint32_t op, uint32_t mode);
    int32_t (*flush)(const char *drive);
};
extern const struct crop_store_api crop_store_api;
void crop_store_step(void); /* worker, every tick */
#endif
