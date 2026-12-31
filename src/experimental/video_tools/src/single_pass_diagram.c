/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Canon's functions and memory, through single_pass_run.c. No hardware by itself: it decides, and single_pass_run.c does it.
 * When a small live picture is counted for a diagram, how, and what becomes of the result (single_pass_diagram.h). */
#include "single_pass.h"
#include "single_pass_diagram.h"
#include "single_pass_map.h"
#include "video_line.h"
#include "video_settings.h"

struct single_pass_diagram_state single_pass_diagram_state;
#define S single_pass_diagram_state

#define LINES_16_9 360u
#define LINES_17_9 338u
#define KIND_YPBPR 2u                     /* Canon's numbers of the diagrams, as in scopes_plan.c and scopes_look.c */
#define KIND_RGB 4u
#define KIND_VECTORSCOPE 8u
#define PIECE_BYTES 5120u                 /* eight rows of a map, four lines of the picture */
_Static_assert(PIECE_BYTES % SINGLE_PASS_ROW_BYTES == 0u && PIECE_BYTES % PASS_PICTURE_LINE_BYTES == 0u, "a piece has whole rows and lines");

/* The count at work: too large for the stack of the worker */
static struct {
    struct single_pass_order order;
    struct single_pass_answer answer;
    struct single_pass_shape shape;
    volatile uint32_t *map;
    uint32_t one_line;                    /* 1: the diagram is that of one line, so what the unit has counted is not used */
    uint32_t piece[PIECE_BYTES / 4u] __attribute__((aligned(32)));
} count;

static void go(uint32_t state, uint32_t wait)
{
    S.state = state;
    S.wait = wait;
}

static void note(uint32_t why, uint32_t place, uint32_t found)
{
    S.why = why;
    S.place = place;
    S.found = found;
}

/* ---- what a count brings, piece by piece ---- */

static void map_take(void *context, const void *piece, uint32_t first, uint32_t bytes)
{
    (void)context;
    if (!count.one_line)
        single_pass_map_rows_write(count.map, first, piece, bytes, &count.shape);
}

static void spot_take(void *context, const void *piece, uint32_t first, uint32_t bytes)
{
    (void)context;
    if (!first)
        single_pass_spot_begin();
    single_pass_spot_lines_take(count.map, piece, bytes / PASS_PICTURE_LINE_BYTES, &count.shape);
    if (first + bytes == count.order.lines.number * PASS_PICTURE_LINE_BYTES)
        single_pass_spot_end(count.map, &count.shape);
}

static void line_take(void *context, const void *piece, uint32_t first, uint32_t bytes)
{
    (void)context;
    (void)first;
    (void)bytes;
    single_pass_line_write(count.map, piece, &count.shape);
}

/* ---- the order ---- */

static uint32_t kind_find(uint32_t canon)
{
    return canon == KIND_VECTORSCOPE ? PASS_VECTORSCOPE : canon == KIND_RGB ? PASS_RGB : canon == KIND_YPBPR ? PASS_YPBPR : PASS_BRIGHTNESS;
}

/* The same settings as the unit would get (scopes_look.c), in the numbers of a single pass */
static void order_make(const struct scopes_plan *plan, volatile uint32_t *map)
{
    struct single_pass_shape *const shape = &count.shape;
    struct single_pass_order *const order = &count.order;
    count.map = map;
    count.one_line = plan->area[6] == SCOPES_ONE_LINE;
    shape->kind = kind_find(plan->area[6]);
    shape->lines = S.lines;
    shape->gain = plan->levels[0];
    shape->first = shape->gain ? single_pass_plan_first_level_calculate(shape->kind, PASS_LEVELS_ALL >> shape->gain, plan->levels[1]) : 0u;
    shape->layout = shape->kind == PASS_VECTORSCOPE || count.one_line ? SINGLE_PASS_ONE_COPY : S.narrow ? SINGLE_PASS_FOUR_COPIES : SINGLE_PASS_COLUMNS_256;
    order->count.lines = (uint16_t)S.lines;
    order->count.copies = shape->layout == SINGLE_PASS_ONE_COPY ? 1u : 4u;
    order->count.columns_256 = shape->layout == SINGLE_PASS_COLUMNS_256;
    order->count.kind = (uint8_t)shape->kind;
    order->count.first_level = (uint16_t)shape->first;
    order->count.levels = (uint16_t)(PASS_LEVELS_ALL >> shape->gain);
    order->buffer = count.piece;
    order->buffer_bytes = sizeof count.piece;
    order->take = map_take;
    order->stop = &S.stop;
    order->lines.first = order->lines.number = 0u;
    order->take_lines = 0;
    if (count.one_line) {
        order->lines.first = (uint16_t)video_line_number(video_settings_state.line_used, S.lines);
        order->lines.number = 1u;
        order->take_lines = line_take;
    } else if (plan->spot) {
        order->lines = single_pass_spot_lines_find(S.lines);
        order->take_lines = spot_take;
    }
}

/* ---- the result ---- */

static void speed_note(uint32_t held_us)
{
    if (count.shape.layout != SINGLE_PASS_COLUMNS_256)
        return;
    if (held_us > SINGLE_PASS_LONG_US)
        S.slow += SINGLE_PASS_LONG_WORTH;
    else if (S.slow)
        --S.slow;
    S.narrow = S.slow > SINGLE_PASS_LONG_MOST;
}

static void refusal_note(const struct single_pass_answer *answer)
{
    if (answer->spoiled.how == PASS_SPOIL_PAINTED)
        note(SINGLE_PASS_WHY_SPOILED | answer->spoiled.part, answer->spoiled.place, answer->spoiled.found);
    else
        note(SINGLE_PASS_WHY_COUNT | answer->refused | (uint32_t)answer->why << 16, answer->misfit.place, answer->misfit.found);
    /* The size of the picture is not asked before: the first count of a live view finds it */
    if (answer->refused == PASS_REFUSED_LINES && (answer->picture.lines_before == LINES_16_9 || answer->picture.lines_before == LINES_17_9))
        S.lines = answer->picture.lines_before;
    if (answer->refused == PASS_REFUSED_CUT || answer->result == PASS_RESULT_STUCK)
        S.narrow = 1u;
}

static uint32_t count_once(const struct scopes_plan *plan, volatile uint32_t *map)
{
    const struct single_pass_answer *const answer = &count.answer;
    order_make(plan, map);
    single_pass_once(&count.order, &count.answer);
    S.result = answer->result;
    S.open = answer->open;
    if (answer->result == PASS_RESULT_GOOD) {
        speed_note(answer->held_us);
        note(0u, 0u, 0u);
        S.held_us = answer->held_us;
        S.refused = S.without = 0u;
        ++S.maps;
        S.wait = SINGLE_PASS_EVERY - 1u;
        return SINGLE_PASS_MAP;
    }
    refusal_note(answer);
    const uint32_t pause = ++S.refused >= SINGLE_PASS_REFUSED_MOST;
    if (pause)
        S.refused = 0u;
    go(SINGLE_PASS_CLOSING, pause ? SINGLE_PASS_PAUSE : 0u);
    return SINGLE_PASS_NOTHING;
}

/* ---- the course ---- */

/* Two looks at least 100 ms apart, so this takes some ticks. @return 1: counts may be ordered */
static uint32_t may_count(void)
{
    struct pass_misfit misfit;
    const enum pass_why why = single_pass_check(&misfit);
    if (why == PASS_WHY_NOT_CHECKED)
        return 0u;
    if (why) {
        note(SINGLE_PASS_WHY_CHECK | why, misfit.place, misfit.found);
        return 0u;                        /* the next tick begins with a first look again */
    }
    go(SINGLE_PASS_COUNTING, 0u);
    return 1u;
}

/* What is open now, for the row in Canon's log and for the sentence in the menu */
static void open_note(void)
{
    const uint32_t alone = PASS_OPEN_READER | PASS_OPEN_RECEIVERS | PASS_OPEN_POWER;
    S.open = single_pass_open_parts();
    if (!(S.open & PASS_OPEN_READER) || S.open & ~alone)
        S.held = 0u;
    else if (S.held < SINGLE_PASS_HELD_LONG)
        ++S.held;
}

/* What an earlier count still holds goes back first, whatever is wanted now. Asked at every tick, also when nothing is held: Canon's answer about the memory can
 * come long after nobody waits for it any more, in playback or in a menu too, and that memory goes back at once. @return 1: nothing is held */
static uint32_t all_is_back(void)
{
    const uint32_t closed = (uint32_t)single_pass_all_is_closed();
    open_note();
    if (closed && S.state == SINGLE_PASS_CLOSING)
        S.state = SINGLE_PASS_LOOKING;
    return closed;
}

void single_pass_diagram_begin(void)
{
    S.slow = S.narrow = 0u;
    S.lines = LINES_16_9;
}

/* The live view needs a moment of calm, and what was checked before does not count any more */
static void begin_anew(void)
{
    S.without = S.refused = 0u;
    if (S.state == SINGLE_PASS_COUNTING)
        S.state = SINGLE_PASS_LOOKING;
    S.wait = SINGLE_PASS_CALM;
}

static uint32_t late(void)
{
    if (S.without < SINGLE_PASS_STALE)
        ++S.without;
    return S.without == SINGLE_PASS_STALE ? SINGLE_PASS_LATE : SINGLE_PASS_NOTHING;
}

uint32_t single_pass_diagram_step(uint32_t wanted, uint32_t fresh, const struct scopes_plan *plan, volatile uint32_t *map)
{
    const uint32_t back = all_is_back();
    if (fresh || !wanted)
        begin_anew();
    if (!wanted) {
        S.slow = S.narrow = 0u;           /* playback or a menu: the live view behind it may be another one, and in 8K MP4 no signal of Canon's says so */
        return SINGLE_PASS_NOTHING;
    }
    if (S.wait) {
        --S.wait;
        return late();
    }
    if (!back)
        return late();
    if (S.state == SINGLE_PASS_LOOKING) {
        S.stop = 0u;                      /* a live view that begins from here on is seen by the looks, or sets it again */
        if (!may_count())
            return late();
    }
    const uint32_t news = count_once(plan, map);
    return news ? news : late();
}

void single_pass_diagram_stop(void)
{
    S.stop = 1u;
}

uint32_t single_pass_diagram_longest(void)
{
    struct single_pass_longest longest;
    single_pass_longest_read(&longest);
    const uint32_t times[] = {longest.last_look_us, longest.receivers_out_us, longest.writer_ask_us, longest.claim_us};
    uint32_t most = 0u;
    for (uint32_t i = 0; i < sizeof times / sizeof times[0]; i++)
        most = times[i] > most ? times[i] : most;
    return most;
}
