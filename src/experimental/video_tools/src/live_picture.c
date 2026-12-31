/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * Which live picture there is for the processor (counted_picture.h): where, how large, and how its colours are coded. Only words of Canon's are read. */
#include "counted_picture.h"
#include "scopes.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

/* Canon's record of the live view: where the copy for the histogram lies */
#define COPY_AT 0x40u
#define COPY_BYTES 8u
/* Canon has three ways to that histogram, one of them in use: width of the picture in memory, width and height of the picture, and in it width, height,
 * x and y of the part without bars */
#define WAYS 3u
#define WAY_BYTES 0x118u
#define WAY_WORDS_AT 0x98u
enum { MEMORY_WIDTH, PICTURE_WIDTH, PICTURE_HEIGHT, PART_WIDTH, PART_HEIGHT, PART_X, PART_Y, WAY_WORDS };
#define PART_LEAST 256u
#define POINTS_AT 4u /* in the record of the count */
/* Canon's description of the picture on each display, in the object of its display task */
#define CODING_BYTES 0x24u
#define CODING_MATRIX 0u
#define CODING_RANGE 4u
#define CODING_CURVE 0xCu

static const struct { uint16_t width, small, height, photo; } displays[2] DATA = {{1024u, 1024u, 576u, 682u}, {1600u, 1408u, 900u, 1066u}};

CODE static uint32_t word(uint32_t address)
{
    return scopes_api.read(address);
}

/* The part that Canon counts, as its own words say it. They fit when it has as many points as Canon has counted */
CODE static uint32_t part_of_way(uint32_t finder, uint32_t points, struct counted_picture *p)
{
    uint32_t w[WAY_WORDS];
    const uint32_t ways = word(CANON_HISTOGRAM_WAYS), way = word(CANON_HISTOGRAM_WAY);
    if (way >= WAYS || !scopes_pointer_ok(ways, WAYS * WAY_BYTES))
        return 0u;
    for (uint32_t i = 0u; i < WAY_WORDS; ++i)
        w[i] = word(ways + way * WAY_BYTES + WAY_WORDS_AT + 4u * i);
    if ((w[MEMORY_WIDTH] != displays[finder].width && w[MEMORY_WIDTH] != displays[finder].small) || w[PICTURE_WIDTH] > w[MEMORY_WIDTH] ||
        w[PICTURE_HEIGHT] > displays[finder].photo)
        return 0u;
    if (w[PART_WIDTH] < PART_LEAST || w[PART_WIDTH] > w[PICTURE_WIDTH] || w[PART_X] > w[PICTURE_WIDTH] - w[PART_WIDTH])
        return 0u;
    if (w[PART_HEIGHT] < PART_LEAST || w[PART_HEIGHT] > w[PICTURE_HEIGHT] || w[PART_Y] > w[PICTURE_HEIGHT] - w[PART_HEIGHT])
        return 0u;
    if (w[PART_WIDTH] * w[PART_HEIGHT] != points)
        return 0u;
    p->pitch = w[MEMORY_WIDTH] / 2u * 5u;
    p->x = (w[PART_X] + 7u) & ~7u;
    p->width = (w[PART_X] + w[PART_WIDTH] - p->x) & ~7u;
    p->y = w[PART_Y];
    p->height = w[PART_HEIGHT];
    return 1u;
}

/* Without these words: the whole width, and as many lines as the points give, 16:9 or a little less. The smaller
 * picture of the viewfinder has too few points for that */
CODE static uint32_t whole_width(uint32_t finder, uint32_t points, struct counted_picture *p)
{
    const uint32_t width = displays[finder].width, most = displays[finder].height;
    p->pitch = width / 2u * 5u;
    p->x = p->y = 0u;
    p->width = width;
    for (p->height = most; p->height >= most - most / 8u; --p->height)
        if (p->height * width == points)
            return 1u;
    return 0u;
}

/* Canon writes the two words of the place for each picture, on the other core, so both have to be the same twice */
CODE static uint32_t place(struct counted_picture *p)
{
    const uint32_t view = word(CANON_LIVE_VIEW_PATH);
    if (!scopes_pointer_ok(view, COPY_AT + COPY_BYTES))
        return 0u;
    p->low = word(view + COPY_AT);
    p->high = word(view + COPY_AT + 4u);
    return word(view + COPY_AT) == p->low && word(view + COPY_AT + 4u) == p->high && picture_high_ok(p->high) && !(p->low & 0xFFu) &&
           p->low <= 0xFFFFFFFFu - p->pitch * (p->y + p->height);
}

CODE static uint32_t coding(uint32_t finder, struct counted_picture *p)
{
    const uint32_t object = word(CANON_DVCTRL), at = object + CANON_PICTURE_ON_DISPLAY + CODING_BYTES * finder;
    if (!scopes_pointer_ok(object, CANON_PICTURE_ON_DISPLAY + 2u * CODING_BYTES))
        return 0u;
    p->matrix = word(at + CODING_MATRIX);
    p->range = word(at + CODING_RANGE);
    p->curve = word(at + CODING_CURVE) & 0xFFu; /* a byte, as in scopes_view.c */
    return p->matrix < PICTURE_MATRICES; /* one more: nothing has been shown yet */
}

CODE uint32_t live_picture(uint32_t finder, struct counted_picture *picture)
{
    const uint32_t count = word(CANON_HISTOGRAM_COUNT);
    if (!scopes_pointer_ok(count, POINTS_AT + 4u))
        return 0u;
    const uint32_t points = word(count + POINTS_AT);
    picture->image = 0u;
    picture->guessed = !part_of_way(finder, points, picture);
    return (!picture->guessed || whole_width(finder, points, picture)) && place(picture) && coding(finder, picture);
}
