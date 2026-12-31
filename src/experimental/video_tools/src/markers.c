/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * Opt-in --marker-lines and --marker-frame (markers.h): finds the live picture on the display, and hands the planned
 * lines to Canon's DrawFrame task. */
#include "markers.h"
#ifdef R5_SCOPES
#include "video_menu.h"
#endif
#ifdef OBSERVER_FIRMWARE
#include "root_native.h"
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

#define TYPE_LINE 4u /* of Canon's loop: item is a line with two ends */
#define TYPE_RECTANGLE 5u
#define PALETTES 4u
#define PALETTE_BYTES (64u * 4u)
#define MASK_75_ENTRY 40u
#define MASK_25_ENTRY 41u
#define BLACK_75 0xC0u
#define BLACK_25 0x40u

/* Entries of the palettes of the AF layer, in the order of the colours and masks in markers.h */
static const uint8_t colours[MARKERS_COLOURS] DATA = {0, 37, 34, 33, 38, 35, 39, 32, 35, MASK_75_ENTRY, 36, MASK_25_ENTRY};

#define REAR_WIDTH 1024u
#define FINDER_WIDTH 1600u
#define REQUESTS 10u /* a draw that is running clears a request at its end, so one can get lost: ask this many times, */
#define APART 5u     /* so many ticks apart (0.1 s), */
#define LATER 250u   /* and then every 5 s for as long as the camera runs */

/* Canon's record of the live view path (CANON_LIVE_VIEW_PATH): where the picture stands on the display */
#define ROW 0x18Cu       /* width and height of the display it was made for */
#define ROW_WHOLE 0x10u  /* from there: width and height of all that live view shows */
#define ROW_PART 0x18u   /* width and height of the part that is recorded */
#define ROW_INSIDE 0x20u /* x and y of that part in the whole */
#define ROW_PLACE 0x28u  /* x and y of that part on the display */
#define ROW_END (ROW + 0x30u)
/* Canon's copy of the settings for its GUI (CANON_GUI_SETTINGS) */
#define SETTING_MODE 0x1F8u /* mode dial */
#define SETTING_MODE_MOVIE 0x14u
#define SETTING_MOVIE_SELECT 0x214u /* 1: movies are chosen */
#define RAM_FIRST 0x1000u
#define RAM_END 0x80000000u

struct markers_state markers_state;
#define S markers_state

_Static_assert(sizeof(struct markers_item) == 20u, "Canon's message to the drawing takes 20 bytes");
_Static_assert(sizeof(struct markers_entry) == 12u, "Canon's loop goes on by 12 bytes");
_Static_assert(sizeof(struct markers_state) == 2532u, "tools/markers.py STATE_BYTES");

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t native_read(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}
CODE static void native_write(uint32_t address, uint32_t value)
{
    *(volatile uint32_t *)(uintptr_t)address = value;
}
const struct markers_api markers_api DATA = {native_read, native_write, root_mod_active};
#endif

CODE static uint32_t word(uint32_t address)
{
    return markers_api.read(address);
}

/* A pointer of Canon's that can be followed for so many bytes. It is 0 until Canon has made the object. */
CODE static uint32_t pointer_ok(uint32_t pointer, uint32_t bytes)
{
    return !(pointer & 3u) && pointer >= RAM_FIRST && pointer <= RAM_END - bytes;
}

/* 1: w x h is wide : high, two percent more or less. Canon rounds its sizes, by half a percent at most. */
CODE static uint32_t has_shape(uint32_t w, uint32_t h, uint32_t wide, uint32_t high)
{
    uint32_t a = w * high, b = h * wide; /* multiplied out, there is no divide instruction */
    return (a > b ? a - b : b - a) * 50u <= b;
}

/* 1: the recorded part lies on the display that is on now. While the display changes, the row can still be the old one. */
CODE static uint32_t on_display(const struct markers_picture *p, uint32_t row)
{
    if (word(row) != p->canvas_w || word(row + 4u) != p->canvas_h || p->canvas_h > p->canvas_w)
        return 0u;
    return p->w && p->h && p->w <= p->canvas_w && p->h <= p->canvas_h && p->x <= p->canvas_w - p->w &&
           p->y <= p->canvas_h - p->h;
}

/* 1: Canon made this row for a photo. Live view then shows 3:2, and the recorded part inside it is 3:2, 16:9, 4:3 or 1:1.
 * After a change from movies to photos the row of the movie is still there for a moment, and it fails here. */
CODE static uint32_t is_photo(const struct markers_picture *p, uint32_t row)
{
    uint32_t all_w = word(row + ROW_WHOLE), all_h = word(row + ROW_WHOLE + 4u);
    if (all_w > p->canvas_w || all_h > p->canvas_h || !has_shape(all_w, all_h, 3u, 2u))
        return 0u;
    if (p->w > all_w || p->h > all_h || word(row + ROW_INSIDE) > all_w - p->w || word(row + ROW_INSIDE + 4u) > all_h - p->h)
        return 0u;
    return has_shape(p->w, p->h, 3u, 2u) || has_shape(p->w, p->h, 16u, 9u) || has_shape(p->w, p->h, 4u, 3u) ||
           has_shape(p->w, p->h, 1u, 1u);
}

/* 1: a movie is 16:9 or 17:9, so from 1.7 to 2.0 times as wide as high */
CODE static uint32_t is_movie(const struct markers_picture *p)
{
    return p->w * 10u >= p->h * 17u && p->w * 10u <= p->h * 20u;
}

/* Where is the picture now? Returns 0 when there is none that lines may stand on. Each step needs the one before it:
 * the mode, Canon's record of the live view, the display, and then the place of the picture on it. */
CODE static uint32_t find_picture(struct markers_picture *p)
{
    uint32_t settings = word(CANON_GUI_SETTINGS), row = word(CANON_LIVE_VIEW_PATH);
    if (!pointer_ok(settings, SETTING_MOVIE_SELECT + 4u) || !pointer_ok(row, ROW_END))
        return 0u;
    uint32_t movie = word(settings + SETTING_MODE) == SETTING_MODE_MOVIE || word(settings + SETTING_MOVIE_SELECT) == 1u;
    row += ROW;
    p->canvas_w = word(CANON_DRAW_FRAME_CANVAS);
    p->canvas_h = word(CANON_DRAW_FRAME_CANVAS + 4u);
    p->x = word(row + ROW_PLACE);
    p->y = word(row + ROW_PLACE + 4u);
    p->w = word(row + ROW_PART);
    p->h = word(row + ROW_PART + 4u);
    if (p->canvas_w != REAR_WIDTH && p->canvas_w != FINDER_WIDTH)
        return 0u; /* HDMI, or a display that is just being changed */
    /* Magnified, a photo keeps the row of the whole picture, but the display shows a part of it */
    if (!movie && (word(CANON_LIVE_VIEW_MAGNIFY_1) || word(CANON_LIVE_VIEW_MAGNIFY_2)))
        return 0u;
    return on_display(p, row) && (movie ? is_movie(p) : is_photo(p, row));
}

#ifdef R5_VIDEO_MENU /* only there a mask can be chosen; without it Canon's palettes stay as they are */
/* The four palettes begin just behind the width and height. Look at all eight words before writing any.
 * A single foreign word leaves all four palettes alone. */
enum { READY, FREE_WORDS, TAKEN };
CODE static uint32_t palette_state(void)
{
    uint32_t missing = 0u, taken = 0u;
    for (uint32_t i = 0u; i < PALETTES; ++i) {
        uint32_t at = CANON_DRAW_FRAME_CANVAS + 8u + i * PALETTE_BYTES;
        uint32_t dark = word(at + 4u * MASK_75_ENTRY), light = word(at + 4u * MASK_25_ENTRY);
        missing |= !dark || !light;
        taken |= (dark && dark != BLACK_75) || (light && light != BLACK_25);
    }
    return taken ? TAKEN : missing ? FREE_WORDS : READY;
}

/* Once after the boot checks, then again while a mask needs the entries. A lost pair can come back by itself. */
CODE static uint32_t shades_ready(void)
{
    uint32_t state = palette_state();
    if (state != FREE_WORDS)
        return state == READY;
    for (uint32_t i = 0u; i < PALETTES; ++i) {
        uint32_t at = CANON_DRAW_FRAME_CANVAS + 8u + i * PALETTE_BYTES;
        markers_api.write(at + 4u * MASK_75_ENTRY, BLACK_75);
        markers_api.write(at + 4u * MASK_25_ENTRY, BLACK_25);
    }
    return palette_state() == READY;
}

#endif

CODE static uint32_t extra_shade(uint16_t colour)
{
    return colour == MARKERS_MASK_75 || colour == MARKERS_MASK_25;
}

CODE static void look(struct markers_look *now)
{
    struct markers_settings *settings = &now->settings;
    markers_choices(settings);
    markers_check(settings);
    now->shown = find_picture(&now->picture) &&
                 (settings->show & (now->picture.canvas_w == REAR_WIDTH ? MARKERS_PANEL : MARKERS_FINDER));
#ifdef R5_SCOPES /* such an image has an entry in Canon's menu that takes the lines away (video_menu.h) */
    now->shown = now->shown && (video_choice() & VIDEO_MARKERS);
#endif
    now->fallback = 0u;
#ifdef R5_VIDEO_MENU
    uint32_t needs = now->shown && (extra_shade(settings->aspect) || extra_shade(settings->safe));
    if (!S.started || needs) {
        uint32_t ready = shades_ready();
        S.started = 1u;
        now->fallback = needs && !ready;
    }
#endif
}

_Static_assert(sizeof(struct markers_settings) == 110u, "compared byte by byte, no gaps between choices");

/* Only one way to say "no lines", or each value of a passing row would make a new list. */
CODE static uint32_t same_look(const struct markers_look *a, const struct markers_look *b)
{
    if (!a->shown || !b->shown)
        return a->shown == b->shown;
    const struct markers_picture *p = &a->picture, *q = &b->picture;
    if (p->canvas_w != q->canvas_w || p->canvas_h != q->canvas_h || p->x != q->x || p->y != q->y ||
        p->w != q->w || p->h != q->h)
        return 0u;
    const uint8_t *x = (const uint8_t *)&a->settings, *y = (const uint8_t *)&b->settings;
    for (uint32_t i = 0u; i < sizeof a->settings; ++i)
        if (x[i] != y[i])
            return 0u;
    return 1u;
}

CODE static void keep(struct markers_look *to, const struct markers_look *from)
{
    volatile uint8_t *out = (volatile uint8_t *)to; /* the image has no memcpy */
    const uint8_t *in = (const uint8_t *)from;
    for (uint32_t i = 0u; i < sizeof *from; ++i)
        out[i] = in[i];
}

/* Canon adds the thickness of a line to the right or below. A mask fills its rectangle without an outline. */
CODE static void put_item(uint32_t i, const struct markers_box *box, uint32_t fallback)
{
    volatile struct markers_item *item = &S.published.item[i];
    uint8_t colour = colours[box->colour];
    item->place[0] = box->x;
    item->place[1] = box->y;
    item->look[2] = 0u;
    item->look[3] = 0u;
    if (box->colour >= MARKERS_MASK_100) {
        S.published.type[i] = TYPE_RECTANGLE;
        item->place[2] = box->w;
        item->place[3] = box->h;
        item->look[0] = 0u;
        item->look[1] = fallback && extra_shade(box->colour) ? colours[MARKERS_MASK_50] : colour;
    } else {
        uint32_t level = box->w >= box->h;
        S.published.type[i] = TYPE_LINE;
        item->place[2] = level ? box->x + box->w - 1u : box->x;
        item->place[3] = level ? box->y : box->y + box->h - 1u;
        item->look[0] = colour;
        item->look[1] = (uint8_t)(level ? box->h : box->w);
    }
}

/* Plans the lines and hands them over. "turn" is odd from before the first change until after the last one, so
 * markers_draw() can tell a list that is only half written. */
CODE static void publish(const struct markers_look *look)
{
    uint32_t count = look->shown ? markers_plan(&look->settings, &look->picture, S.boxes) : 0u;
    __atomic_store_n(&S.turn, S.turn + 1u, __ATOMIC_RELAXED);
    __atomic_thread_fence(__ATOMIC_SEQ_CST); /* odd before anything changes */
    for (uint32_t i = 0u; i < count; ++i)
        put_item(i, &S.boxes[i], look->fallback);
    S.published.count = count;
    S.published.canvas_w = look->shown ? look->picture.canvas_w : 0u;
    S.published.canvas_h = look->shown ? look->picture.canvas_h : 0u;
    __atomic_thread_fence(__ATOMIC_SEQ_CST); /* complete before turn is even */
    __atomic_store_n(&S.turn, S.turn + 1u, __ATOMIC_RELAXED);
    S.any |= count;
    S.requests = REQUESTS;
    S.wait = 0u;
}

CODE void markers_step(void)
{
    if (!markers_api.active())
        return; /* the boot checks refused the mod: without the hook there is nothing to ask Canon for */
    look(&S.now);
    /* Two equal pictures and choices make a new list with the shade available now. If only the palette
     * changes, wait for two looks at it too, so a passing change does not start another run of redraws. */
    if (!same_look(&S.now, &S.before)) {
        keep(&S.before, &S.now);
    } else {
        uint32_t steady = S.now.fallback == S.before.fallback;
        S.before.fallback = S.now.fallback;
        if (!same_look(&S.now, &S.used) || (steady && S.now.fallback != S.used.fallback)) {
            publish(&S.now);
            keep(&S.used, &S.now);
        }
    }

    /* Ask Canon to draw its layer again, but only while it is shown, and never before the first line of this start */
    if (S.wait)
        --S.wait;
    if (!S.wait && S.any && word(CANON_DRAW_FRAME_SHOWN) == 1u) {
        markers_api.write(CANON_DRAW_FRAME_REQUEST, 1u);
        if (S.requests)
            --S.requests;
        S.wait = S.requests ? APART : LATER;
    }
}

/* Copies the published list. Returns 0 when the worker was writing it meanwhile: the copy may be half old, half new. */
CODE static uint32_t take_list(void)
{
    uint32_t start = __atomic_load_n(&S.turn, __ATOMIC_RELAXED);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    const volatile uint32_t *from = (const volatile uint32_t *)&S.published; /* volatile: the image has no memcpy */
    uint32_t *to = (uint32_t *)&S.drawn;
    for (uint32_t i = 0u; i < sizeof S.drawn / 4u; ++i)
        to[i] = from[i];
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    return !(start & 1u) && __atomic_load_n(&S.turn, __ATOMIC_RELAXED) == start;
}

CODE void markers_draw(struct markers_table *table)
{
    /* Only Canon's own table with its ten objects gets our lines; anything else goes on as it is */
    if (table->entries != CANON_DRAW_FRAME_OBJECTS || table->count != MARKERS_CANON_ENTRIES)
        return;
    if (!take_list() || !S.drawn.count)
        return; /* the worker asks for the next draw */
    if (word(CANON_DRAW_FRAME_CANVAS) != S.drawn.canvas_w || word(CANON_DRAW_FRAME_CANVAS + 4u) != S.drawn.canvas_h)
        return; /* made for the other display */
    uint32_t n = 0u, from = table->entries;
    for (; n < S.drawn.count; ++n) {
        S.entries[n].type = S.drawn.type[n];
        S.entries[n].item = (uint32_t)(uintptr_t)&S.drawn.item[n];
        S.entries[n].visible = 1u;
    }
    for (uint32_t i = 0u; i < MARKERS_CANON_ENTRIES; ++i, ++n, from += sizeof(struct markers_entry)) {
        S.entries[n].type = word(from);
        S.entries[n].item = word(from + 4u);
        S.entries[n].visible = word(from + 8u);
    }
    table->entries = (uint32_t)(uintptr_t)S.entries;
    table->count = n;
}
