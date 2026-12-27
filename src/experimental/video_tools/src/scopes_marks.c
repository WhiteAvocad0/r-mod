/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * Part of --scopes with --video-menu: what the diagram counts apart is marked in the live picture too. For the types with a spot that is a
 * square in the middle, for Select Line a line across the picture. Without it nobody could tell which part of the scene the trace belongs to.
 *
 * Canon's task DrawFrame does the drawing, on the layer of the AF frames, so nothing of it is ever in a photo or a movie. Its table has room for ten
 * objects, and Canon makes eight of them at the start. R Mod asks Canon's own function for a square and a line in the two free places once, when the
 * first mark is wanted, and from then on only changes, shows and hides them.
 *
 * Nobody locks this table. A picture that is drawn in the middle of a change can show the mark wrong once; the next one is right. */
#include "scopes.h"
#include "scopes_marks.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
const struct scopes_marks_api scopes_marks_api DATA = {
    (uint32_t(*)(uint32_t))CANON_FRAME_OBJECT_MAKE,
    (void (*)(uint32_t, uint32_t, uint32_t))CANON_FRAME_OBJECT_SET,
    (void (*)(uint32_t, uint32_t))CANON_FRAME_OBJECT_SHOW,
};
#else
#define CODE
#define DATA
#endif

struct scopes_marks_state scopes_marks_state;
#define S scopes_marks_state
_Static_assert(sizeof(struct scopes_marks_state) == 56u, "tools/video_page.py OBJECTS");

/* Canon's table: kind, address of the object (0: this place is free), visible. Ours stand behind Canon's */
#define PLACE(n) (CANON_DRAW_FRAME_OBJECTS + 12u * (n))
#define OF_CANON 8u
#define KIND_LINE 4u
#define KIND_SQUARE 5u
#define SQUARE PLACE(OF_CANON)
#define LINE PLACE(OF_CANON + 1u)
static const uint8_t kinds[] DATA = {KIND_SQUARE, KIND_LINE};
#define OBJECTS (sizeof kinds)
/* Canon's numbers for what can be set of a line and of a square */
enum { LINE_X = 56, LINE_Y, LINE_TO_X, LINE_TO_Y, LINE_COLOUR, LINE_THICK };
enum { SQUARE_X = 62, SQUARE_Y, SQUARE_WIDTH, SQUARE_HEIGHT, SQUARE_EMPTY, SQUARE_INSIDE, SQUARE_COLOUR, SQUARE_THICK };
#define ORANGE 38u /* entry of Canon's palettes of this layer; the framing lines are yellow */

/* Canon's record of the live view (CANON_LIVE_VIEW_PATH): where the picture stands on the display */
#define ROW 0x18Cu     /* width and height of the display that it was made for */
#define ROW_PART 0x18u /* width and height of the picture */
#define ROW_AT 0x28u   /* its corner */
#define ROW_END (ROW + 0x30u)
#define LEAST_LINES 100u /* no live picture is smaller; a square in less than ten lines would have the height 0 */
#define REAR_WIDTH 1024u
#define FINDER_WIDTH 1600u

#define REQUESTS 10u /* a draw that is running clears a request at its end, so one can get lost: ask this many times, */
#define APART 5u     /* so many ticks apart (0.1 s), */
#define LATER 250u   /* and then every 5 s, without an end */

CODE static uint32_t word(uint32_t address)
{
    return scopes_api.read(address);
}

/* Our object n stands in its place */
CODE static uint32_t is_there(uint32_t n)
{
    return word(PLACE(OF_CANON + n)) == kinds[n] && word(PLACE(OF_CANON + n) + 4u);
}

CODE static uint32_t all_there(void)
{
    for (uint32_t n = 0u; n < OBJECTS; ++n)
        if (!is_there(n))
            return 0u;
    return 1u;
}

/* Canon's function takes the first free place. So all eight of Canon's have to be there, or one of ours would stand in a place that Canon still needs.
 * Returns 0 when it is not so now; it is tried again every 5 seconds. */
CODE static uint32_t make_all(void)
{
    if (S.pause) {
        --S.pause;
        return 0u;
    }
    S.pause = LATER;
    if (word(CANON_DRAW_FRAME_LAST) != PLACE(OF_CANON - 1u))
        return 0u;
    for (uint32_t n = 0u; n < OF_CANON; ++n)
        if (!word(PLACE(n) + 4u))
            return 0u;
    for (uint32_t n = 0u; n < OBJECTS; ++n) /* one that an earlier try has made stays */
        if (!is_there(n) && (word(PLACE(OF_CANON + n) + 4u) || scopes_marks_api.make(kinds[n]) != PLACE(OF_CANON + n)))
            return 0u;
    S.pause = 0u;
    return 1u;
}

/* Where the live picture stands on the display that shows the diagram. 0: not known just now, for example while the display changes. */
CODE static uint32_t find_picture(uint32_t *x, uint32_t *y, uint32_t *w, uint32_t *h)
{
    const uint32_t wide = word(CANON_DRAW_FRAME_CANVAS), high = word(CANON_DRAW_FRAME_CANVAS + 4u), record = word(CANON_LIVE_VIEW_PATH), row = record + ROW;
    if (wide != (scopes_state.plan.layer[0] ? FINDER_WIDTH : REAR_WIDTH) || !scopes_pointer_ok(record, ROW_END))
        return 0u;
    if (word(row) != wide || word(row + 4u) != high || high > wide)
        return 0u;
    *w = word(row + ROW_PART);
    *h = word(row + ROW_PART + 4u);
    *x = word(row + ROW_AT);
    *y = word(row + ROW_AT + 4u);
    if (*w > wide || *h > high || *x > wide - *w || *y > high - *h)
        return 0u;
    return *h >= LEAST_LINES && *w * 10u >= *h * 17u && *w * 10u <= *h * 20u; /* a movie is 16:9 or 17:9 */
}

/* So many points of a length on the display. The image has no division */
#define PART(length, of, whole) ((length) * ((of) * 65536u / (whole)) >> 16)

/* The mark that belongs over the picture now: the same part of it that the unit counts apart (scopes_look.c) */
CODE static void look(struct scopes_mark *mark)
{
    const uint32_t one_line = scopes_state.plan.area[6] == SCOPES_ONE_LINE;
    uint32_t x, y, w, h;
    mark->kind = mark->x = mark->y = mark->w = mark->h = 0u;
    if (!scopes_state.shown || !(scopes_state.plan.spot || one_line) || !find_picture(&x, &y, &w, &h))
        return;
    if (one_line) {
        mark->kind = KIND_LINE;
        mark->x = x;
        mark->w = w;
        mark->y = y + (h * video_settings_state.line_used >> 16);
        return;
    }
    mark->kind = KIND_SQUARE;
    mark->x = x + PART(w, SCOPES_SPOT_LEFT, SCOPES_SPOT_COLUMNS);
    mark->w = x + PART(w, SCOPES_SPOT_RIGHT, SCOPES_SPOT_COLUMNS) - mark->x;
    mark->y = y + PART(h, SCOPES_SPOT_TOP, SCOPES_SPOT_LINES);
    mark->h = y + PART(h, SCOPES_SPOT_BOTTOM, SCOPES_SPOT_LINES) - mark->y;
}

CODE static uint32_t same(const struct scopes_mark *a, const struct scopes_mark *b)
{
    return a->kind == b->kind && a->x == b->x && a->y == b->y && a->w == b->w && a->h == b->h;
}

/* First the properties, then what is seen. Returns 0 while Canon has no object for us */
CODE static uint32_t publish(const struct scopes_mark *mark)
{
    if (mark->kind && !all_there() && !make_all())
        return 0u;
    S.made = 1u;
    const uint32_t thick = scopes_state.plan.layer[0] ? 4u : 3u; /* the viewfinder has more points */
    if (mark->kind == KIND_LINE) {
        const uint32_t values[] = {mark->x, mark->y, mark->x + mark->w - 1u, mark->y, ORANGE, thick};
        for (uint32_t i = 0u; i < sizeof values / sizeof *values; ++i)
            scopes_marks_api.set(LINE, LINE_X + i, values[i]);
    }
    if (mark->kind == KIND_SQUARE) {
        const uint32_t values[] = {mark->x, mark->y, mark->w, mark->h, 1u, 0u, ORANGE, thick};
        for (uint32_t i = 0u; i < sizeof values / sizeof *values; ++i)
            scopes_marks_api.set(SQUARE, SQUARE_X + i, values[i]);
    }
    __atomic_thread_fence(__ATOMIC_SEQ_CST); /* DrawFrame can run on the other core */
    for (uint32_t n = 0u; n < OBJECTS; ++n)
        if (is_there(n)) /* when only one is left of the two, it has to be hidden as well */
            scopes_marks_api.show(PLACE(OF_CANON + n), mark->kind == kinds[n]);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    S.requests = REQUESTS;
    S.wait = 0u;
    return 1u;
}

CODE void scopes_marks_step(void)
{
    if (!scopes_api.active())
        return; /* the boot checks refused the mod */
    struct scopes_mark now;
    look(&now);
    if (S.shown.kind && !all_there())
        S.shown.kind = 0u; /* Canon has made its table anew, so our mark is not seen any more: show it again */
    /* Canon can be writing the place of the picture just now, so a mark counts when two looks in a row agree. Hiding does not wait */
    if ((!now.kind || same(&now, &S.before)) && !same(&now, &S.shown) && publish(&now))
        S.shown = now;
    S.before = now;

    /* Ask Canon to draw its layer again, but only while it is shown, and never before the first mark of this start */
    if (S.wait)
        --S.wait;
    if (!S.wait && S.made && word(CANON_DRAW_FRAME_SHOWN) == 1u) {
        scopes_api.write(CANON_DRAW_FRAME_REQUEST, 1u);
        if (S.requests)
            --S.requests;
        S.wait = S.requests ? APART : LATER;
    }
}
