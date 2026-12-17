#ifndef R5_CROP_MENU_H
#define R5_CROP_MENU_H
/* Opt-in --crop-ratio camera: a ratio X:Y typed in the menu.
 *
 * WHERE. The menu page Cropping/aspect ratio (DlgMnCropAspect.c, callback E0BC6284 (event, ...), dialog handle at
 * 0x37250, nonzero 0x37254 while it swallows keys). Its XPan row is focus id 25. The page does nothing with the trash
 * button (event 0x10000014). On that row the mod opens Canon's own on-screen keyboard with it, E09AE492(type).
 *
 * NOTHING IS STORED BY CANON. A keyboard type says which setting the text belongs to. Type 17 belongs to none: it has
 * digits and ':' '.' '/' '-' on one page, room for 20 characters, no starting text, no check and no question, and
 * Canon's store function E09B1096(17, text) only writes a line to its debug log (E09B11C8 -> E09B17B8). No Canon code
 * opens type 17. The hook at that function copies the text, which Canon frees right after, and lets Canon go on.
 *
 * THEN. When the page is on top again (event 0x800) the text is read: X and Y, each up to 4 digits and 3 used decimals, with
 * ':' '/' '-' or 'x' between, or a single number for X:1. The height is 8192 * Y / X to the nearest multiple of 16.
 * crop_ratio_set takes it only if it is one of the heights and Canon has no photo in work. Otherwise the ratio stays,
 * and the page's text line says why, once. No text means no change.
 *
 * TEXT LINE. Canon fills it with string 271 at a focus change (E0BC5E6E, text widget 9) through its string getter,
 * which the Q label's hook already owns (q_label_hooks.S). That one request gets the mod's text. */
#define CROP_MENU_PAGE 0x00037250
#define CROP_MENU_CALLBACK_RESUME 0xe0bc628d
#define CROP_MENU_STORE_RESUME 0xe09b10a1
#define CROP_MENU_EVENT_TRASH 0x10000014
#define CROP_MENU_EVENT_TOP 0x800
#define CROP_MENU_CONSUMED 101 /* the callback's own "done" */
#ifndef __ASSEMBLER__
#include <stdint.h>
#define CROP_MENU_SWALLOWS UINT32_C(0x00037254)
#define CROP_MENU_ROW 25u
#define CROP_MENU_KEYBOARD 17u
#define CROP_MENU_TEXT_BYTES 21u
#define CROP_MENU_LINE_BYTES 32u
#define CROP_MENU_OPEN UINT32_C(0xe09ae493)
#define CROP_MENU_DIALOG UINT32_C(0xe0749023) /* dialog of a handle */
#define CROP_MENU_FOCUS UINT32_C(0xe07ca8b7)  /* (dialog, uint16_t *id) */
#define CROP_MENU_SHOW UINT32_C(0xe0bc5e6f)   /* (focus id): fills the text line */
#define CROP_MENU_SHOW_RETURN UINT32_C(0xe0bc5e99)
#define CROP_MENU_WIDGET 9u
#define CROP_MENU_WIDGET_KIND UINT32_C(0x010c0900)

uint32_t crop_menu_parse(const char *text);                /* a height, or 0 */
uint32_t crop_menu_event(uint32_t event);                  /* 1: the mod used the event */
void crop_menu_store(uint32_t type, const char *text);     /* before Canon's store function */
const char *crop_menu_text(uint32_t sp);                   /* sp at the string getter's entry; 0: not our line */
void crop_menu_page_entry(void), crop_menu_store_entry(void);
#endif
#endif
