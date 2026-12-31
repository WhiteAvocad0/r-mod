/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_FILE_CANON_H
#define R5_VIDEO_FILE_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for the files with the settings. The camera's table is in video_file.inc; a test puts in its own. */
struct video_file_api {
    uint32_t (*idle)(void); /* 1: no clip runs, no photo is in work, Canon's GUI is there */
    uint32_t (*choosing)(void); /* 1: the menu in which the user chooses is still open */
    int32_t (*mount)(const char *drive); /* 1: the card can be used */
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
extern const struct video_file_api video_file_api;
#endif
