/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * Opt-in --playback-scopes (counted_picture.h): does playback show one image that stands, and where does it lie in memory? Only words of Canon's are
 * read, at every tick anew, so each answer ends as soon as its reason is over. Canon writes them on the other core and without a lock, so none of them
 * decides alone: the record of the picture, the address that the display has, and the number of the image have to fit together. */
#include "counted_picture.h"
#include "scopes.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

#define FINDER 1u /* CANON_DISPLAY_DEVICE; 0 is the rear screen, higher numbers are displays on a cable */
#define ASKED_FOR_4K 4u /* bit of CANON_DISPLAY_MEMORY_USE: 4K over HDMI */
#define ONE_IMAGE 1u
#define HISTOGRAM_PAGE 2u /* INFO shows the page with Canon's own histogram */
#define PLAYER_STATE 0x1Cu
#define PLAYER_STANDS 1u /* 0: no clip; higher: it runs, or goes on by one picture */
#define CLIP_IS_OPEN 1u
/* In the object of the display task: a record of the picture that each display shows, and a word that is not 0 while nothing is shown */
#define RECORD_REAR 0x1C8u
#define RECORD_FINDER 0x390u
#define NOTHING_SHOWN 0xB4u
/* Words of the record */
enum { USED = 0, DISPLAY = 1, LOW = 2, HIGH = 3, KIND = 4, MEMORY_WIDTH = 5, MEMORY_HEIGHT = 6, WIDTH = 11, HEIGHT = 12, MATRIX = 13, RANGE = 14, CURVE = 25, WORDS = 26 };
#define KIND_10_BITS 0u
#define SHOWN_AT 0x68u /* in the manager of picture memory: low and high word of the address that the display has */
/* What can be counted. The copy unit needs multiples of 32 bytes */
#define WIDTH_LEAST 256u
#define HEIGHT_LEAST 128u
#define WIDTH_MOST (PICTURE_LINE_BYTES / 5u * 2u)
#define HEIGHT_MOST 4096u
#define UNIT_BYTES 32u

CODE static uint32_t word(uint32_t address)
{
    return scopes_api.read(address);
}

/* One image, as large as it is, and its file is there */
CODE static uint32_t one_image(void)
{
    static const struct { uint32_t address, value; } wanted[] DATA = {
        {CANON_GUI_MODE, CANON_GUI_MODE_IS_PLAYBACK}, {CANON_ERROR_NUMBER, 0u}, {CANON_PLAYBACK_VIEW, ONE_IMAGE},
        {CANON_PLAYBACK_IMAGES, 1u}, {CANON_PLAYBACK_WAITS, 0u}, {CANON_PLAYBACK_ENLARGED, 0u},
    };
    for (uint32_t i = 0u; i < sizeof wanted / sizeof *wanted; ++i)
        if (word(wanted[i].address) != wanted[i].value)
            return 0u;
    return word(CANON_PLAYBACK_INFO_PAGE) != HISTOGRAM_PAGE;
}

/* A photo without a dialog over it, or a clip whose player says that it stands. What the word of the dialog holds while a clip is open is not known, so it
 * counts for photos */
CODE static uint32_t stands(void)
{
    const uint32_t player = word(CANON_PLAYBACK_PLAYER);
    const uint32_t state = scopes_pointer_ok(player, PLAYER_STATE + 4u) ? word(player + PLAYER_STATE) : 0u;
    if (word(CANON_PLAYBACK_CLIP_OPEN) == CLIP_IS_OPEN)
        return state == PLAYER_STANDS;
    return state <= PLAYER_STANDS && !word(CANON_PLAYBACK_DIALOG);
}

CODE uint32_t playback_view(void)
{
    const uint32_t display = word(CANON_DISPLAY_DEVICE);
    if (!one_image() || !stands() || word(CANON_DISPLAY_OUTPUT) > FINDER || (word(CANON_DISPLAY_MEMORY_USE) & ASKED_FOR_4K) || display > FINDER)
        return 0u;
    if (!video_setting_is(display == FINDER ? VIDEO_SET_SCOPE_FINDER : VIDEO_SET_SCOPE_REAR, VIDEO_ON))
        return 0u;
    return SCOPES_VISIBLE | (display == FINDER ? SCOPES_ON_FINDER : 0u);
}

/* The record of the display, and does the display really have this picture? Canon writes the record before it changes the picture */
CODE static uint32_t record(uint32_t finder, uint32_t w[WORDS])
{
    const uint32_t object = word(CANON_DVCTRL), manager = word(CANON_DISPLAY_MEMORIES + 4u * finder);
    if (!scopes_pointer_ok(object, RECORD_FINDER + 4u * WORDS) || !scopes_pointer_ok(manager, SHOWN_AT + 8u) || word(object + NOTHING_SHOWN))
        return 0u;
    for (uint32_t i = 0u; i < WORDS; ++i)
        ((volatile uint32_t *)w)[i] = word(object + (finder ? RECORD_FINDER : RECORD_REAR) + 4u * i);
    return w[USED] == 1u && w[DISPLAY] == finder && word(manager + SHOWN_AT) == w[LOW] && word(manager + SHOWN_AT + 4u) == w[HIGH];
}

/* A photo, and the first picture of a clip, are drawn into one block of memory and leave black sides in it. A clip that has run fills its memory */
CODE static uint32_t without_sides(struct counted_picture *p)
{
    if (p->width != word(CANON_PLAYBACK_BLOCK) || p->height != word(CANON_PLAYBACK_BLOCK + 4u))
        return 1u;
    const uint32_t x = word(CANON_PLAYBACK_DRAWN), y = word(CANON_PLAYBACK_DRAWN + 4u), width = word(CANON_PLAYBACK_DRAWN + 8u);
    const uint32_t height = word(CANON_PLAYBACK_DRAWN + 12u);
    if (width > p->width || x > p->width - width || height > p->height || y > p->height - height)
        return 0u;
    p->x = (x + 7u) & ~7u;
    p->width = x + width > p->x ? x + width - p->x : 0u;
    p->y = y;
    p->height = height;
    return 1u;
}

/* The whole memory of the picture can be read by the copy unit */
CODE static uint32_t place_ok(const struct counted_picture *p, const uint32_t w[WORDS])
{
    return picture_high_ok(p->high) && !(p->low & (UNIT_BYTES - 1u)) && !(p->pitch & (UNIT_BYTES - 1u)) &&
           p->width <= w[MEMORY_WIDTH] && p->height <= w[MEMORY_HEIGHT] && p->height <= HEIGHT_MOST && p->low <= 0xFFFFFFFFu - p->pitch * p->height;
}

CODE uint32_t playback_picture(uint32_t finder, struct counted_picture *picture)
{
    uint32_t w[WORDS];
    picture->image = word(CANON_PLAYBACK_IMAGE);
    if (!picture->image || !record(finder, w) || w[KIND] != KIND_10_BITS || w[MATRIX] >= PICTURE_MATRICES || w[MEMORY_WIDTH] > WIDTH_MOST)
        return 0u;
    picture->low = w[LOW];
    picture->high = w[HIGH];
    picture->pitch = w[MEMORY_WIDTH] / 2u * 5u;
    picture->x = picture->y = 0u;
    picture->width = w[WIDTH];
    picture->height = w[HEIGHT];
    picture->matrix = w[MATRIX];
    picture->range = w[RANGE];
    picture->curve = w[CURVE];
    if (!place_ok(picture, w) || !without_sides(picture))
        return 0u;
    picture->width &= ~7u;
    return picture->width >= WIDTH_LEAST && picture->height >= HEIGHT_LEAST;
}
