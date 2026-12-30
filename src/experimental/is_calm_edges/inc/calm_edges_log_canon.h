/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_CALM_EDGES_LOG_CANON_H
#define R5_CALM_EDGES_LOG_CANON_H
#include <stdint.h>
/* The card, as calm_edges_log.c uses it. A test puts in its own */
struct ce_log_api {
    uint32_t (*idle)(void);                                                                       /* 1: no clip, no photo job */
    int32_t (*mount)(const char *drive);                                                          /* 1: the card can be used */
    int32_t (*open)(const char *path, uint32_t mode);                                             /* below 3: no file */
    int32_t (*map)(uint32_t *bus, uint32_t address, uint32_t bytes, uint32_t zero, uint32_t one); /* 0: good */
    int32_t (*write)(int32_t file, uint32_t unused, uint32_t low, uint32_t high, uint32_t bytes); /* bytes */
    int32_t (*unmap)(uint32_t address, uint32_t bytes, uint32_t zero, uint32_t one);
    int32_t (*close)(int32_t file); /* below 0: refused */
    int32_t (*flush)(const char *drive);
    uint32_t (*error)(void); /* of the call before */
};
extern const struct ce_log_api ce_log_api;
#endif
