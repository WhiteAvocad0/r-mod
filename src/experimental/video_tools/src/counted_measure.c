/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware by itself: decides, and picture_lines_driver.c brings the lines of the picture.
 * One measurement of a picture by the processor (counted_picture.h), in portions: empty the counts, count line after line, make the map of the diagram.
 *
 * It uses three of the four maps of the waveform unit, which rests meanwhile: the middle two hold the counts, the first and the last one take turns with
 * the diagram. So the diagram on the screen stays until the next one is complete. Each line comes from the newest live picture; when that is another one,
 * with other bars or colours, the measurement begins anew. In playback each image is measured once. */
#include "counted.h"
#include "counted_picture.h"
#include "scopes.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

struct counted_measure_state counted_measure_state;
#define S counted_measure_state
enum { WAITING, EMPTYING, COUNTING, DRAWING, MEASURED };
#define STEADY 3u   /* ticks after the first one */
#define WAIT_MOST 25u /* ticks, half a second, for a live picture that stays the same */
#define LOOKS 8u    /* at the live picture in one tick, that did not find the right one */
/* Microseconds of a tick of 20 ms: less in a clip, where the worker has more to do. And portions, if the timer should stand still */
#define SHARE 8000u
#define SHARE_IN_CLIP 4000u
#define PORTIONS_MOST 256u
#define WORDS_AT_ONCE 512u /* emptied */
#define EMPTYINGS (COUNTS_HALF * 2u * 2u / 4u / WORDS_AT_ONCE)
#define LINES_MOST 300u /* so many or fewer are counted, spread over the picture */
#define FIRST_COUNTS 1u /* map: this one and the next */
#define OTHER_MAP 3u    /* for the diagram, in turn with map 0 */
_Static_assert(COUNTS_HALF * 2u <= SCOPES_MAP_BYTES && OTHER_MAP < SCOPES_MAPS, "a half of the counts fits into a map");

CODE void counted_measure_reset(void)
{
    S.phase = WAITING;
    S.other = S.waited = S.way = 0u;
}

#ifdef R5_CIE /* only its button asks for them */
CODE void counted_measure_again(void)
{
    if (S.phase == MEASURED)
        counted_measure_reset();
}
CODE uint32_t counted_measure_says(void)
{
    const uint32_t phase = S.phase;
    return phase == MEASURED ? COUNTED_STANDS : phase == WAITING ? COUNTED_RESTS : COUNTED_WORKS;
}
#endif

CODE static uint32_t playback(void)
{
    return S.choice & COUNTED_PLAYBACK;
}

CODE static uint32_t picture_now(struct counted_picture *now)
{
    const uint32_t finder = (S.choice & SCOPES_ON_FINDER) != 0u;
    now->guessed = 0u;
#ifdef R5_PLAYBACK
    if (playback())
        return playback_picture(finder, now);
#endif
#ifdef R5_CIE
    return live_picture(finder, now);
#else
    return 0u;
#endif
}

/* The place counts in playback only: the live picture has another one each time */
CODE static uint32_t same_place(const struct counted_picture *a, const struct counted_picture *b)
{
    return !playback() || (a->low == b->low && a->high == b->high && a->image == b->image);
}

CODE static uint32_t same(const struct counted_picture *a, const struct counted_picture *b)
{
    return same_place(a, b) && a->pitch == b->pitch && a->x == b->x && a->y == b->y && a->width == b->width && a->height == b->height && a->matrix == b->matrix &&
           a->range == b->range && a->curve == b->curve;
}

/* As a sum of words: the image has no memcpy */
CODE static void copy(struct counted_picture *to, const struct counted_picture *from)
{
    for (uint32_t i = 0u; i < sizeof *to / 4u; ++i)
        ((volatile uint32_t *)to)[i] = ((const uint32_t *)from)[i];
}

/* Is the picture of this measurement there? COUNTED_FINE: yes, in "now". Canon writes the words of the live picture on the other core, so a look can find
 * some that do not belong together, again and again: then it is asked anew, and no line is counted. COUNTED_OTHER only when the same other picture, and
 * nothing else, was there in four ticks; ticks without any picture between them do not count. It is in S.next. PASSING: another one, but not for so long.
 * Without Canon's words for the part its place is only guessed, and a guess counts for nothing once those words were there. In playback one look decides. While a measurement waits every picture is another one */
enum { PASSING = COUNTED_OTHER + 1 };
CODE static uint32_t look(struct counted_picture *now)
{
    uint32_t seen = 0u;
    do {
        const uint32_t there = picture_now(now) && !(now->guessed && S.way);
        if (there && S.phase != WAITING && same(now, &S.picture)) {
            S.other = S.waited = 0u;
            return COUNTED_FINE;
        }
        if (playback() && S.phase != WAITING)
            return COUNTED_OTHER;
        ++S.looks;
        if (!there)
            continue;
        if (!same(now, &S.next)) {
            copy(&S.next, now);
            S.other = 0u;
        }
        S.way |= !now->guessed;
        seen = 1u;
        if (S.phase == WAITING && S.way)
            break;
    } while (!playback() && S.looks < LOOKS);
    if (!seen)
        return COUNTED_NO_PICTURE;
    return ++S.other > STEADY ? (uint32_t)COUNTED_OTHER : (uint32_t)PASSING;
}

CODE static void halves(volatile uint16_t *half[2])
{
    half[0] = (volatile uint16_t *)scopes_api.map(FIRST_COUNTS);
    half[1] = (volatile uint16_t *)scopes_api.map(FIRST_COUNTS + 1u);
}

/* ---- what is counted, by the kind of diagram ---- */
#define OF_KIND(kind) ((S.choice & COUNTED_KIND) == (kind))

/* Every S.step-th line, from the first one on. S.points: how many points they have */
CODE static void choose_lines(void)
{
    uint32_t lines = S.picture.height;
    for (S.step = 1u; lines > LINES_MOST; S.step *= 2u)
        lines = (lines + 1u) / 2u;
    S.points = S.picture.width * lines;
}

/* 0: its colours are coded in a way that is not known */
CODE static uint32_t begin_counts(void)
{
#ifdef R5_CIE
    if (OF_KIND(COUNTED_CIE))
        return counted_cie_begin(&S.picture, S.points);
#endif
#ifdef R5_PLAYBACK
    if (OF_KIND(COUNTED_OF_UNIT))
        counted_unit_begin(&S.picture, S.points);
#endif
    return 1u;
}

CODE static void count_points(const uint8_t *points, volatile uint16_t *const half[2])
{
    const uint32_t pairs = S.picture.width / 2u;
#ifdef R5_CIE
    if (OF_KIND(COUNTED_CIE))
        counted_cie_points(points, pairs, half);
#endif
#ifdef R5_PLAYBACK
    if (OF_KIND(COUNTED_OF_UNIT))
        counted_unit_points(points, pairs, half);
#ifdef R5_HISTOGRAM
    if (OF_KIND(COUNTED_HISTOGRAM))
        counted_histogram_points(points, pairs, S.picture.matrix == PICTURE_601, half);
#endif
#endif
}

/* All points are counted */
CODE static void end_counts(volatile uint16_t *const half[2])
{
#ifdef R5_CIE
    if (OF_KIND(COUNTED_CIE) && (S.choice & COUNTED_DETAIL))
        counted_cie_lines(half);
#endif
#if defined(R5_PLAYBACK) && defined(R5_HISTOGRAM)
    if (OF_KIND(COUNTED_HISTOGRAM))
        counted_histogram_bars((S.choice & COUNTED_DETAIL) != 0u, S.points, half);
#endif
    (void)half;
}

/* A line of the finished map, and after the last one what stands over all of them */
CODE static void draw_row(volatile uint16_t *const half[2])
{
    volatile uint32_t *const map = scopes_api.map(S.map), *const row = map + COUNTED_WORDS * S.at;
#ifdef R5_CIE
    if (OF_KIND(COUNTED_CIE))
        counted_cie_row(S.at, half, row);
#endif
#ifdef R5_PLAYBACK
    if (OF_KIND(COUNTED_OF_UNIT)) {
        counted_unit_row(S.at, half, row);
        if (S.at == COUNTED_ROWS - 1u)
            counted_unit_finish(map);
    }
#ifdef R5_HISTOGRAM
    if (OF_KIND(COUNTED_HISTOGRAM))
        counted_histogram_line(S.at, video_setting_is(VIDEO_SET_WAVEFORM_SCALE, VIDEO_ON), row);
#endif
#endif
}

/* ---- the portions ---- */

/* The picture has been the same for a moment */
CODE static uint32_t begin(uint32_t shown)
{
    choose_lines();
    if (!begin_counts())
        return COUNTED_CODING;
    if (!picture_lines_ready())
        return COUNTED_NO_COPY;
    S.map = shown == 0u ? OTHER_MAP : 0u;
    S.at = 0u;
    S.phase = EMPTYING;
    return COUNTED_FINE;
}

CODE static void empty(void)
{
    volatile uint32_t *const to = scopes_api.map(FIRST_COUNTS + S.at / (EMPTYINGS / 2u)) + S.at % (EMPTYINGS / 2u) * WORDS_AT_ONCE;
    for (uint32_t i = 0u; i < WORDS_AT_ONCE; ++i)
        to[i] = 0u;
    if (++S.at == EMPTYINGS) {
        S.phase = COUNTING;
        S.at = 0u;
    }
}

/* The next line, of the picture that is there now */
CODE static uint32_t count(void)
{
    struct counted_picture now;
    volatile uint16_t *half[2];
    const uint32_t why = look(&now);
    if (why)
        return why;
    const uint8_t *const points = picture_lines_copy(&now, S.at);
    if (!points)
        return COUNTED_NO_COPY;
    halves(half);
    count_points(points, half);
    S.at += S.step;
    if (S.at < now.height)
        return COUNTED_FINE;
    end_counts(half);
    S.phase = DRAWING;
    S.at = 0u;
    return COUNTED_FINE;
}

/* The next line of the map. The picture can have changed after its last line was asked for, so the finished map waits here until it is there again */
CODE static uint32_t draw(void)
{
    struct counted_picture now;
    volatile uint16_t *half[2];
    if (S.at < COUNTED_ROWS) {
        halves(half);
        draw_row(half);
        if (++S.at < COUNTED_ROWS)
            return COUNTED_FINE;
    }
    const uint32_t why = look(&now);
    if (why)
        return why;
    S.phase = MEASURED;
    return COUNTED_READY;
}

CODE static uint32_t portion(void)
{
    switch (S.phase) {
    case EMPTYING: empty(); return COUNTED_FINE;
    case COUNTING: return count();
    default: return draw();
    }
}

/* Asked before each portion: a clip can begin in the middle of a tick */
CODE static uint32_t share(void)
{
    return scopes_api.read(CANON_RECORDING_STATE) ? SHARE_IN_CLIP : SHARE;
}

/* Portions until the share of this tick is used up. The timer counts down */
CODE static uint32_t work(void)
{
    const uint32_t from = scopes_api.read(CANON_MICROSECOND_TIMER);
    uint32_t i = 1u, why = portion(); /* one in any case, also when Canon's tasks have used up the time before it */
    for (; i < PORTIONS_MOST && !why && from - scopes_api.read(CANON_MICROSECOND_TIMER) < share(); ++i)
        why = portion();
    return why == COUNTED_NO_PICTURE && i > 1u ? (uint32_t)PASSING : why; /* the tick has brought something, so it is none without a picture */
}

/* A picture has to be the same in four ticks. When none is that for half a second, the last one of Canon's words will do: it comes again */
CODE static uint32_t wait(uint32_t shown)
{
    struct counted_picture now;
    const uint32_t why = look(&now);
    if (why == COUNTED_NO_PICTURE) {
        if (playback())
            S.other = 0u;
        return why;
    }
    if (why == PASSING && (++S.waited < WAIT_MOST || !S.way || playback()))
        return COUNTED_FINE;
    copy(&S.picture, &S.next);
    S.waited = 0u;
    return begin(shown);
}

CODE uint32_t counted_measure_step(uint32_t choice, uint32_t shown)
{
    struct counted_picture now;
    S.choice = choice;
    S.looks = 0u;
    if (S.phase == WAITING)
        return wait(shown);
    /* A diagram that stands: counted.c gives a live picture that is away half a second */
    uint32_t why = S.phase == MEASURED ? look(&now) : work();
    if (why == PASSING && ++S.waited >= WAIT_MOST) /* others for half a second, and never its own: that one does not come again */
        why = COUNTED_OTHER;
    if (why == COUNTED_OTHER) { /* another movie mode, other colours, or another image; or the user has left the image */
        S.phase = WAITING;
        S.waited = 0u;
    }
    return why == PASSING ? (uint32_t)COUNTED_FINE : why;
}
