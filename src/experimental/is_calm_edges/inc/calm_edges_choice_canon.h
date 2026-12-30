/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_CALM_EDGES_CHOICE_CANON_H
#define R5_CALM_EDGES_CHOICE_CANON_H
#include <stdint.h>
#include "calm_edges_canon.h"
#include "calm_edges_entry.h"
/* What the choice Calm Edges needs of Canon's menu and quick control: the functions that Canon calls of ours, the ones that we call of Canon's,
 * and where our own tables are, which Canon reads. All of it runs on Canon's task CtrlSrv but ce_choice_api.clean and the card. */
#ifdef OBSERVER_FIRMWARE
#define CE_WRITE(address, value) (*(volatile uint32_t *)(uintptr_t)(address) = (value))
#else
void ce_host_write(uint32_t address, uint32_t value); /* the test's camera */
#define CE_WRITE(address, value) ce_host_write(address, value)
#endif

/* Canon's three lines in the list, and its symbol of Enhanced with its length, as we know them: only their checksums, ce_sum() */
#ifdef OBSERVER_FIRMWARE
#define CE_LINES_SUM 0x7668B77Bu
#define CE_PICTURE_SUM 0xF4383614u
#else
extern uint32_t ce_host_lines_sum, ce_host_picture_sum; /* the test's camera has invented ones */
#define CE_LINES_SUM ce_host_lines_sum
#define CE_PICTURE_SUM ce_host_picture_sum
#endif

/* ---- Canon's own functions behind the hooks of the choice (calm_edges_entry.h, calm_edges_hooks.S) ---- */
uint32_t ce_list_lines_original(uint32_t *lines, uint32_t *count);
void ce_list_row_original(uint32_t value);
uint32_t ce_quick_buttons_original(uint32_t entry);
uint32_t ce_quick_symbol_original(uint32_t entry, uint32_t value, uint32_t symbol);
uint32_t ce_quick_pick_original(uint32_t entry, uint32_t value);
uint32_t ce_choices_original(uint32_t list);
uint32_t ce_submenu_mark_original(uint32_t index);
uint32_t ce_submenu_tap_original(uint32_t item, uint32_t event);
/* ---- called by calm_edges_hooks.S ---- */
uint32_t ce_value_show(uint32_t value, uint32_t from);
uint32_t ce_value_take(uint32_t value, uint32_t now);
/* ---- no hooks: Canon finds these in our copy of its record of the list, in the lines of the list, and in a word of its RAM ---- */
uint32_t ce_list_get_entry(void);           /* for CANON_DIGITAL_IS_GET */
uint32_t ce_list_set_entry(uint32_t value); /* for CANON_DIGITAL_IS_SET */
void ce_list_help_entry(uint32_t *numbers, uint32_t *texts, uint32_t *count); /* for CANON_DIGITAL_IS_HELP */
uint32_t ce_images_entry(void);             /* for CANON_IMAGES_GETTER, any task: where the table of all pictures stands */

struct ce_choice_api {
    uint32_t (*get)(void);                                                             /* Canon's setting: 0 Off, 1 On, 2 Enhanced */
    uint32_t (*set)(uint32_t value);
    void (*text)(uint32_t dialog, uint32_t property, uint32_t number, uint32_t item);  /* writes a text of Canon's table into a dialog */
    uint32_t (*letters)(uint32_t number);                                              /* where a text begins, in the language in use */
    void (*help)(uint32_t *numbers, uint32_t *texts, uint32_t *count);                 /* the help below the list; writes nothing when there is none to show */
    void (*clean)(uint32_t start, uint32_t bytes);                                     /* out of the cache into the memory */
};
extern const struct ce_choice_api ce_choice_api;

/* The overview page and the page behind its entry Digital IS (calm_edges_overview.c); "dialog" first */
struct ce_overview_api {
    uint32_t (*photo)(void);                                                          /* 1: photo mode */
    uint32_t (*set)(uint32_t entry, uint32_t value);                                  /* a setting of the shooting screens; comes back to ce_value_take() */
    uint32_t (*framed)(void);                                                         /* 1: each button has a back and can be touched */
    void (*show)(uint32_t dialog, uint32_t item, uint32_t on);
    void (*focus)(uint32_t dialog, uint32_t item);
    void (*data)(uint32_t dialog, uint32_t property, const uint32_t *value, uint32_t bytes, uint32_t item);
    void (*place)(uint32_t rectangle, const uint16_t *row);                           /* a button with its four items */
    uint32_t (*width)(uint32_t dialog, uint32_t item);
    void (*picture_place)(uint32_t dialog, uint32_t picture, uint32_t zero, uint32_t width, uint32_t height, uint32_t item);
    void (*color)(uint32_t dialog, uint32_t color, uint32_t item);
    uint32_t (*color_of)(uint32_t zero, uint32_t event);                              /* of a button on which a finger does this */
    uint32_t (*touched)(uint32_t dialog);                                             /* the item under the finger */
    void (*focus_read)(uint32_t dialog, uint32_t *item);                              /* writes the lower half */
    void (*help_hide)(uint32_t dialog);
    void (*sound)(void);
    void (*close)(uint32_t item);
    void (*draw)(uint32_t dialog);
};
extern const struct ce_overview_api ce_overview_api;
#define CE_ENTRY_DIGITAL_IS 54u /* Canon's number of the setting on these screens */

/* Addresses of ours that Canon gets */
struct ce_own { uint32_t text, record, get, set, help, getter, table, symbol, values; };
#ifdef OBSERVER_FIRMWARE
extern const struct ce_own ce_own;
#else
extern struct ce_own ce_own;
#endif

/* The card, as calm_edges_keep.c uses it */
struct ce_keep_api {
    uint32_t (*idle)(void);                                                                       /* 1: no clip, no photo job */
    int32_t (*mount)(const char *drive);                                                          /* 1: the card can be used */
    int32_t (*open)(const char *path, uint32_t mode);                                             /* below 3: no file */
    uint32_t *(*uncached)(uint32_t *buffer, uint32_t bytes);                                      /* Canon reads only into memory outside the cache */
    int32_t (*read)(int32_t file, uint32_t *buffer, uint32_t bytes);
    int32_t (*close)(int32_t file);
    int32_t (*remove)(const char *path);
    int32_t (*create)(const char *path);
    int32_t (*map)(uint32_t *bus, uint32_t address, uint32_t bytes, uint32_t zero, uint32_t one); /* 0: good */
    int32_t (*write)(int32_t file, uint32_t unused, uint32_t low, uint32_t high, uint32_t bytes); /* bytes */
    int32_t (*unmap)(uint32_t address, uint32_t bytes, uint32_t zero, uint32_t one);
    int32_t (*flush)(const char *drive);
};
extern const struct ce_keep_api ce_keep_api;
#endif
