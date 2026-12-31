/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_PAGE_CANON_H
#define R5_VIDEO_PAGE_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for the pages in Canon's menu. The camera's table is in video_page.c; a test puts in its own. */
struct video_page_touch { uint32_t item, kind, zero; };
struct video_page_list { uint32_t item, two; };
typedef uint32_t (*video_page_event)(uint32_t event, uint32_t a, uint32_t b);
typedef void (*video_page_press)(uint32_t item, uint32_t b);
struct video_page_api {
    uint32_t (*read)(uint32_t address);
    void (*write)(uint32_t address, uint32_t value);
    uint32_t (*ask)(uint32_t function, uint32_t item, uint32_t action, uint32_t *state); /* calls the function in tab_touch */
    unsigned (*active)(void); /* root_native.c root_mod_active: the boot checks passed */
    /* Canon's functions of a page; "page" is the number that make() has given */
    uint32_t (*make)(uint32_t number, video_page_event event, void (*end)(void)); /* odd or 0: refused */
    uint32_t (*dialog)(uint32_t page);                                           /* 0: the page is gone */
    void (*title)(uint32_t page, uint32_t text);
    void (*menu_field)(uint32_t page, uint32_t zero);
    void (*touch)(uint32_t page, uint32_t state[6], uint32_t six, uint32_t zero, uint32_t zero2, uint32_t zero3, video_page_press press);
    void (*rows)(uint32_t page, const uint16_t *items, uint32_t count, uint32_t zero);
    void (*touch_fields)(uint32_t page, const struct video_page_touch *fields, uint32_t count);
    void (*show)(uint32_t page);
    void (*remove)(uint32_t page);
    uint32_t (*row_event)(uint32_t page, uint32_t item, uint32_t a, uint32_t b);
    void (*list_opens)(uint32_t page);
    void (*list_closes)(uint32_t page);
    /* and of the items in its dialog */
    void (*lists)(uint32_t dialog, uint32_t (*opens)(void), uint32_t (*closes)(uint32_t reason), const struct video_page_list *lists, uint32_t count);
    void (*set)(uint32_t dialog, uint32_t property, const void *value, uint32_t bytes, uint32_t item);
    void (*get)(uint32_t dialog, uint32_t property, const void **value, uint16_t *bytes, uint32_t item);
    void (*focus)(uint32_t dialog, uint16_t *item);
    void (*value)(uint32_t dialog, uint32_t item, uint32_t value);
    void (*draw)(uint32_t dialog);
    void (*grey)(uint32_t dialog, uint32_t item, uint32_t values, uint32_t grey); /* of a list: how many values, 0 when it is grey */
    void (*visible)(uint32_t dialog, uint32_t item, uint32_t visible);
    uint32_t (*title_dialog)(uint32_t page); /* the window with the title, 0: the page is gone */
    /* Canon's screen that says why something cannot be used */
    void (*reason_make)(uint32_t *state, uint32_t one, uint32_t kind, uint32_t kind2);
    void (*reason_open)(uint32_t text, uint32_t zero, uint32_t *state);
    /* Fields for a finger that are no rows. "targets": item, kind, group */
    void (*touch_state)(uint32_t dialog, uint32_t kind, uint32_t state[6], uint32_t bytes, const struct video_page_touch *targets, uint32_t count);
    void (*touch_more)(uint32_t dialog, const struct video_page_touch *targets, uint32_t count);
    /* Canon's drawing. Lock and hold, then unlock and resume, in this order: after it the screen changes once. They do not count */
    void (*lock)(void);
    void (*hold)(void);
    void (*unlock)(void);
    void (*resume)(void);
};
extern const struct video_page_api video_page_api;
#endif
