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
#define YELLOW 37u   /* entry of Canon's palettes of this layer */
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

_Static_assert(sizeof(struct markers_line) == 20u, "Canon's message to the drawing takes 20 bytes");
_Static_assert(sizeof(struct markers_entry) == 12u, "Canon's loop goes on by 12 bytes");
_Static_assert(sizeof(struct markers_state) == 632u, "tools/markers.py STATE_BYTES");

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

/* 1: the two looks ask for the same lines */
CODE static uint32_t same_look(const struct markers_look *a, const struct markers_look *b)
{
    const struct markers_picture *p = &a->picture, *q = &b->picture;
    return a->shown == b->shown && p->canvas_w == q->canvas_w && p->canvas_h == q->canvas_h && p->x == q->x && p->y == q->y &&
           p->w == q->w && p->h == q->h;
}

/* Plans the lines and hands them over. "turn" is odd from before the first change until after the last one, so
 * markers_draw() can tell a list that is only half written. */
CODE static void publish(const struct markers_look *look)
{
    struct markers_box box[MARKERS_BOXES];
    uint32_t count = look->shown ? markers_plan(&look->picture, box) : 0u; /* before turn is odd, to keep that time short */
    __atomic_store_n(&S.turn, S.turn + 1u, __ATOMIC_RELAXED);
    __atomic_thread_fence(__ATOMIC_SEQ_CST); /* odd before anything changes */
    for (uint32_t i = 0u; i < count; ++i) {
        /* A box becomes a line by its two ends. Its shorter side is the thickness, which Canon adds to the right or below. */
        volatile struct markers_line *line = &S.published.line[i];
        uint32_t level = box[i].w >= box[i].h;
        line->x0 = box[i].x;
        line->y0 = box[i].y;
        line->x1 = level ? box[i].x + box[i].w - 1u : box[i].x;
        line->y1 = level ? box[i].y : box[i].y + box[i].h - 1u;
        line->colour = YELLOW;
        line->thickness = (uint8_t)(level ? box[i].h : box[i].w);
    }
    S.published.count = count;
    S.published.canvas_w = look->picture.canvas_w;
    S.published.canvas_h = look->picture.canvas_h;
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
    struct markers_look now;
    now.shown = find_picture(&now.picture);
#ifdef R5_SCOPES /* such an image has an entry in Canon's menu that takes the lines away (video_menu.h) */
    now.shown = now.shown && (video_choice() & VIDEO_MARKERS);
#endif
    if (!now.shown) /* only one way to say "no lines", or each value of a passing row would make a new list */
        now.picture.canvas_w = now.picture.canvas_h = now.picture.x = now.picture.y = now.picture.w = now.picture.h = 0u;
    /* Canon can be writing the row just now, so only what two looks in a row agree on counts */
    if (same_look(&now, &S.before) && !same_look(&now, &S.used)) {
        publish(&now);
        S.used = now;
    }
    S.before = now;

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
        S.entries[n].type = TYPE_LINE;
        S.entries[n].item = (uint32_t)(uintptr_t)&S.drawn.line[n];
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
