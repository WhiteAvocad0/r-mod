/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * Opt-in --false-color (false_color.h): looks what the camera shows, and decides when the level unit of the display gets which ranges and colours. */
#include "level_ranges_driver.h"
#ifdef R5_VIDEO_MENU
#include "video_settings.h"
#endif
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif
#if !defined(R5_FALSE_COLOR) || R5_FALSE_COLOR < 1 || R5_FALSE_COLOR > 3
#error "R5_FALSE_COLOR says on which displays the colours are"
#endif

#define SECOND 50u            /* ticks */
#define DISPLAYS 2u           /* 0: rear screen, 1: viewfinder */
/* Canon's record of the picture on a display (CANON_DVCTRL, from CANON_PICTURE_ON_DISPLAY on) */
#define PICTURE_BYTES 0x24u
#define PICTURE_GAMMA 0xCu
#define PICTURE_CLIP 0x14u
/* Canon's copy of the settings for its GUI (CANON_GUI_SETTINGS) */
#define SETTING_MODE 0x1F8u /* mode dial */
#define SETTING_MODE_MOVIE 0x14u
#define SETTING_MOVIE_SELECT 0x214u /* 1: movies are chosen */
#define RAM_FIRST 0x1000u
#define RAM_END 0x80000000u
#define QUICK_TRIES 5u             /* refusals in a row without a pause */
#define ALERT_SILENT (3u * SECOND) /* the highlight alert switches range 0 once in a second */

/* The colours, from the red, green and blue beside them */
static const struct level_colour colours[FALSE_RANGES] DATA = {
    [FALSE_PURPLE] = {64u, 222u, 196u}, /* 178, 0, 254 */
    [FALSE_BLUE] = {32u, 240u, 118u},   /* 0, 0, 255 */
    [FALSE_GREEN] = {173u, 42u, 26u},   /* 0, 255, 0 */
    [FALSE_PINK] = {183u, 120u, 162u},  /* 255, 178, 178 */
    [FALSE_YELLOW] = {219u, 16u, 138u}, /* 255, 255, 0 */
    [FALSE_RED] = {63u, 102u, 240u},    /* 255, 0, 0 */
};

struct false_color_state false_color_state;
#define S false_color_state

_Static_assert(sizeof(struct false_color_state) == 56u, "tools/false_color.py STATE_BYTES");

CODE static uint32_t word(uint32_t address)
{
    return false_color_api.read(address);
}

/* A pointer of Canon's that can be followed for so many bytes. It is 0 until Canon has made the object. */
CODE static uint32_t pointer_ok(uint32_t pointer, uint32_t bytes)
{
    return !(pointer & 3u) && pointer >= RAM_FIRST && pointer <= RAM_END - bytes;
}

CODE static uint32_t movie_mode(void)
{
    uint32_t settings = word(CANON_GUI_SETTINGS);
    return pointer_ok(settings, SETTING_MOVIE_SELECT + 4u) &&
           (word(settings + SETTING_MODE) == SETTING_MODE_MOVIE || word(settings + SETTING_MOVIE_SELECT) == 1u);
}

/* 1: Canon's highlight alert has range 0. That is the blinking of blown highlights in playback, and it uses this range too:
 * a second on, a second off. Canon's word for it comes a second before the first switch. If the word stays and the range has
 * not changed for three seconds, the alert does not run, and the word counts no longer. */
CODE static uint32_t alert_holds(uint32_t display)
{
    uint32_t now = level_ranges_first(display);
    if (!word(CANON_HIGHLIGHT_ALERT) || now != S.alert_word)
        S.alert_still = 0u;
    else if (S.alert_still < ALERT_SILENT)
        ++S.alert_still;
    S.alert_word = now;
    return word(CANON_HIGHLIGHT_ALERT) && S.alert_still < ALERT_SILENT;
}

#ifdef R5_VIDEO_MENU
/* The displays that were chosen in the menu, or none until the file with the settings was read */
CODE static uint32_t displays(void)
{
    const uint32_t chosen = video_setting_used(VIDEO_SET_FALSE_COLOR);
    return video_setting_is(VIDEO_SET_FALSE_COLOR, chosen) ? chosen : 0u;
}
#define LEVELS_OF(gamma, clip, range) false_color_levels_chosen(video_setting_used(VIDEO_SET_COLOUR_LEVELS), gamma, clip, range)
#else
#define displays() (uint32_t)R5_FALSE_COLOR
#define LEVELS_OF false_color_levels
#endif

/* 1: the colours belong on this display now. The first no counts. */
CODE static uint32_t wanted(uint32_t display)
{
    if (S.wait || !(displays() >> display & 1u))
        return 0u;
    /* Only the live picture itself: no menu, no playback, no settings screen of Canon's, and no error */
    if (word(CANON_ERROR_NUMBER) || word(CANON_GUI_MODE) || !movie_mode())
        return 0u;
    if (!level_ranges_lit(display) || alert_holds(display))
        return 0u;
    /* Canon has the unit on at this picture: the user has switched the zebra on */
    return level_ranges_run(display) != 0u;
}

/* The key to the colours reads it on another task: one word, written once */
CODE static void complete_is(uint32_t display, uint32_t complete)
{
    __atomic_store_n(&S.complete[display], complete, __ATOMIC_RELAXED);
}

/* Switches our ranges off again; called at every tick until used[] is 0. The unit's own word is Canon's and stays. */
CODE static void leave(uint32_t display)
{
    complete_is(display, 0u);
    if (!level_ranges_lit(display))
        return; /* Canon's functions would refuse: as soon as the display is on again */
    for (uint32_t i = FALSE_PURPLE + 1u; i < FALSE_RANGES; ++i)
        if (level_range_off(display, i))
            return;
    /* Range 0 stays as it is when the highlight alert has set it meanwhile */
    const uint32_t first = level_ranges_first(display);
    if (first == LEVEL_RANGES_DARK)
        return; /* gone off since: later, as above */
    uint32_t alert = word(CANON_HIGHLIGHT_ALERT) && !(first & LEVEL_RANGE_MODE);
    if (!alert && level_range_off(display, FALSE_PURPLE))
        return;
    S.used[display] = 0u;
    S.alert_word = level_ranges_first(display);
}

/* The six ranges for the picture that Canon shows now, into S.range. Returns 1 when one of them has changed. */
CODE static uint32_t levels_changed(uint32_t picture)
{
    struct false_range next[FALSE_RANGES];
    uint32_t changed = 0u;
    LEVELS_OF(word(picture + PICTURE_GAMMA) & 0xFFu, word(picture + PICTURE_CLIP) & 0xFFFFu, next);
    for (uint32_t i = 0u; i < FALSE_RANGES; ++i) {
        changed |= next[i].from != S.range[i].from || next[i].to != S.range[i].to;
        S.range[i].from = next[i].from;
        S.range[i].to = next[i].to;
    }
    return changed;
}

/* Ticks until the next try after so many refusals in a row: none at first, then 2, 5 and 10 seconds, without an end. A refusal
 * says that the display is off or a number is out of range, never that the hardware is lost. */
CODE static uint32_t pause_after(uint32_t refused)
{
    if (refused < QUICK_TRIES)
        return 0u;
    return refused == QUICK_TRIES ? 2u * SECOND : refused == QUICK_TRIES + 1u ? 5u * SECOND : 10u * SECOND;
}

/* Writes the ranges when they are not in the unit, or when the picture has another curve or brightest code */
CODE static void enter(uint32_t display)
{
    uint32_t state = word(CANON_DVCTRL);
    if (!pointer_ok(state, CANON_PICTURE_ON_DISPLAY + DISPLAYS * PICTURE_BYTES))
        return; /* Canon has no record of a picture yet */
    uint32_t changed = levels_changed(state + CANON_PICTURE_ON_DISPLAY + display * PICTURE_BYTES);
    /* Canon switches range 0 off by itself when the display goes off; then all six are written again */
    if (!changed && S.complete[display] && level_ranges_first(display) == (LEVEL_RANGE_ON | LEVEL_RANGE_OURS))
        return;
    S.used[display] = 1u; /* before the first write: whatever comes, leave() has to follow */
    complete_is(display, 0u);
    for (uint32_t i = 0u; i < FALSE_RANGES; ++i)
        if (level_range_paint(display, i, &S.range[i], &colours[i])) {
            S.wait = pause_after(++S.refused);
            leave(display);
            return;
        }
    S.refused = 0u;
    complete_is(display, 1u);
    S.alert_word = level_ranges_first(display); /* our own change of range 0 is not the alert's */
}

CODE void false_color_step(void)
{
    if (!false_color_api.active())
        return; /* the boot checks refused the mod */
    uint32_t display = word(CANON_DISPLAY_DEVICE) == 1u;
    if (S.used[!display])
        leave(!display); /* the user looks at the other display now */
    if (S.wait)
        --S.wait;
    if (wanted(display))
        enter(display);
    else if (S.used[display])
        leave(display);
}
