/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * Opt-in --false-color-key (false_color_key.h): what the key shows, and its six colours. */
#include "false_color_key.h"
#ifdef R5_VIDEO_MENU
#include "video_settings.h"
#define KEY_IS_ON video_setting_is(VIDEO_SET_COLOUR_KEY, VIDEO_ON) /* chosen on R Mod's page in the menu */
#else
#define KEY_IS_ON 1
#endif
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct false_color_key_state false_color_key_state;
#define S false_color_key_state
_Static_assert(sizeof(struct false_color_key_state) == 1140u, "tools/false_color_key.py STATE_BYTES");

/* Canon's table of colours: opacity, red, green, blue in each word */
#define TABLE_BYTES (4u * 512u)
#define UNUSED 0xFFFF00FFu /* the magenta in the places that Canon does not use */
/* Place and size in the steps of live_dialog.h: below the first row of Canon's signs */
#define LEFT 12
#define TOP 60
#define WIDTH 44
#define HEIGHT 18
#define POINTS 11u

/* Places in Canon's table that Canon does not use, from dark to bright */
enum { PLACE_BLACK = 0x13B, PLACE_LOW, PLACE_GRAY, PLACE_PLUS_1, PLACE_HIGH, PLACE_CLIP = 0x147 };

/* The colours are those of false_color.c, which has them in the form that the display wants */
static const struct {
    uint32_t place, colour;
} colours[FALSE_RANGES] DATA = {
    {PLACE_BLACK, 0xFFB200FEu},  {PLACE_LOW, 0xFF0000FFu},  {PLACE_GRAY, 0xFF00FF00u},
    {PLACE_PLUS_1, 0xFFFFB2B2u}, {PLACE_HIGH, 0xFFFFFF00u}, {PLACE_CLIP, 0xFFFF0000u},
};

/* All the fields, then the words on them: what comes later is drawn on top */
#define FIELD(n, place) {LIVE_ITEM_FIELD, LEFT + (n) * WIDTH, TOP, WIDTH, HEIGHT, place, 0u, .word = ""}
#define WORD(n, letters) {LIVE_ITEM_WORD, LEFT + (n) * WIDTH, TOP, WIDTH, HEIGHT, 0u, POINTS, .word = letters}
static const struct live_dialog_item items[2u * FALSE_RANGES] DATA = {
    FIELD(0, PLACE_BLACK),  FIELD(1, PLACE_LOW),  FIELD(2, PLACE_GRAY),
    FIELD(3, PLACE_PLUS_1), FIELD(4, PLACE_HIGH), FIELD(5, PLACE_CLIP),
    WORD(0, "Black"),       WORD(1, "Low"),       WORD(2, "18%"),
    WORD(3, "+1"),          WORD(4, "High"),      WORD(5, "Clip"),
};

CODE static uint32_t word(uint32_t address)
{
    return live_dialog_api.read(address);
}

/* Puts the six colours into Canon's table. Returns 0 when there is no table, or when one of the places holds something else: then nothing is
 * written, and there is no key. First all are looked at, then written. */
CODE static uint32_t put_colours(void)
{
    const uint32_t table = word(CANON_GUI_COLOURS);
    if (word(CANON_GUI_COLOURS_READY) != 1u || (table & 3u) || table < 0x1000u || table > 0x80000000u - TABLE_BYTES)
        return 0u;
    for (uint32_t i = 0u; i < FALSE_RANGES; ++i) {
        const uint32_t there = word(table + 4u * colours[i].place);
        if (there != UNUSED && there != colours[i].colour)
            return 0u;
    }
    for (uint32_t i = 0u; i < FALSE_RANGES; ++i) { /* all is asked again: Canon can have changed the table meanwhile */
        const uint32_t there = word(table + 4u * colours[i].place);
        if (word(CANON_GUI_COLOURS) != table || (there != UNUSED && there != colours[i].colour))
            return 0u;
        if (there == UNUSED)
            live_dialog_api.write(table + 4u * colours[i].place, colours[i].colour);
    }
    return 1u;
}

/* The key belongs on a display that shows the colours now. While it stands, its colours are put back if Canon has written its table. */
CODE static uint32_t wanted(uint32_t view[LIVE_VIEW_WORDS])
{
    const uint32_t display = word(CANON_GUI_DISPLAY);
    view[0] = display;
    view[1] = view[2] = view[3] = 0u;
    /* false_color.c writes "complete" on the worker, and this is also asked on Canon's task: one word, read once */
    return display < 2u && __atomic_load_n(&false_color_state.complete[display], __ATOMIC_RELAXED) && live_dialog_picture(display) &&
           KEY_IS_ON && (!S.live.dialog || put_colours());
}

CODE static uint32_t write_key(const uint32_t view[LIVE_VIEW_WORDS])
{
    (void)view;
    return put_colours() ? live_dialog_write(CANON_DIALOGS, items, 2u * FALSE_RANGES, S.resource, sizeof S.resource) : 0u;
}

/* Canon's calls for this dialog */
CODE static void apply(uint32_t time, uint32_t request);
CODE static uint32_t event(uint32_t dialog, uint32_t context, uint32_t number, uint32_t value, uint32_t argument);
CODE static void cancelled(uint32_t time, uint32_t request)
{
    (void)time;
    live_dialog_cancelled(&S.live, request);
}
static const struct live_dialog_owner owner DATA = {LIVE_KEY_OF_FALSE_COLOR, S.resource, wanted, write_key, apply, cancelled, event};
CODE static void apply(uint32_t time, uint32_t request)
{
    (void)time;
    live_dialog_apply(&S.live, &owner, request);
}
CODE static uint32_t event(uint32_t dialog, uint32_t context, uint32_t number, uint32_t value, uint32_t argument)
{
    (void)context;
    (void)value;
    return live_dialog_event(&S.live, &owner, dialog, number, argument);
}

CODE void false_color_key_step(void)
{
    if (!false_color_api.active())
        return; /* the boot checks refused the mod */
    live_dialog_step(&S.live, &owner);
}
