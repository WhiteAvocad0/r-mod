/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_CALM_EDGES_SCREEN_CANON_H
#define R5_CALM_EDGES_SCREEN_CANON_H
#include <stdint.h>
/* Canon's window system, as calm_edges_screen.c uses it. A test puts in its own */
typedef void (*ce_call)(uint32_t time, uint32_t request);
typedef uint32_t (*ce_handler)(uint32_t dialog, uint32_t context, uint32_t event, uint32_t value, uint32_t argument);
struct ce_screen_api {
    void (*write)(uint32_t address, uint32_t value);
    uint32_t (*count)(uint32_t queue, uint32_t *messages);                                     /* 0: good */
    uint32_t (*timer)(uint32_t ms, ce_call run, ce_call cancelled, uint32_t request);          /* odd or 0: refused */
    uint32_t (*create)(uint32_t zero, uint32_t zero2, ce_handler event, uint32_t number, uint32_t context); /* the same */
    void (*pass_keys)(uint32_t dialog, uint32_t zero);
    void (*place)(uint32_t dialog, uint32_t display);
    void (*show)(uint32_t dialog);
    void (*draw)(uint32_t dialog);
    void (*destroy)(uint32_t dialog);
};
extern const struct ce_screen_api ce_screen_api;
#endif
