/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges, the part on R Mod's worker, every 20 ms (calm_edges_camera.h). Ten times a second it looks at lens, movie mode and [Digital IS]
 * and tells the hook what it may do. The hook sees a change by itself in its first picture; here Canon's words then stay for two seconds
 * more, until all of it is settled. And it picks the line for the screen. Reads only. */
#include "calm_edges_camera.h"
#include "calm_edges_choice.h"
#include "calm_edges_part.h"
#ifdef OBSERVER_FIRMWARE
#include "root_native.h"
#else
unsigned root_mod_active(void);
#endif

/* Ticks of 20 ms */
#define LOOK 5u
#define SETTLES 100u  /* longer than Canon needs for a change, and than the soft way back to its words */
#define CLIP 50u      /* a second: so long after a clip the camera may still go back to the movie mode of its standby */
#define WAITS 5u      /* looks, half a second: so long a change by REC may take until recorder and picture rate are as they should be. Canon needs up to 0.3 s */
#define TROUBLE 5u    /* looks, half a second: a reason that lasts shorter needs no settling after it, our words go out and in softly */
#define STEADY 50u    /* a new state is said when it is a second old: lens and movie mode change in several steps */
#define PASSING 200u  /* what may last only a moment is said after four seconds */
#define READ 250u     /* how long a line stands there */
/* 24 to 60 pictures a second: here the mean turning rate of a picture still stands when its words are ready. At 60 it was the right one in all pictures of two clips.
 * A standby at 30 and its clip at 60 so have the same source: the calculation begins anew when that one changes */
#define RATED_US 16000u
#define PERIOD_FIRST 8u  /* pictures after which the measured time between two of them is taken at first, */
#define PERIOD_WHOLE 64u /* and over so many it is measured then */
#define PERIOD_LEAST 4000u
#define PERIOD_MOST 100000u
#define SHORTEST 14u     /* mm, calm_edges_strength_find() */
#define FOCAL_MOST 2000u
#define MEASURED_FOCAL 35u
/* CANON_LENS_DATA, what the lens says about itself */
#define AT_MOUNT 0x54u   /* highest byte: 0 EF, 3 RF */
#define AT_NAME 0x5Au    /* the byte before it is the length */
#define AT_SPECIAL 0xF0u /* the two bytes in the middle: two pictures side by side */
#define NAME_BYTES 40u
#define LIVE_FOCAL 0x40u /* CANON_LENS_LIVE */
/* A row of CANON_MOVIE_ROWS: how large the picture from the sensor is, and which part of it is shown */
#define ROM 0xE0000000u
#define ROM_ROOM 0x03FFFF00u
#define DRIVES 50u
#define ROW_WIDTH 0x64u  /* last column and last line */
#define ROW_ZOOM 0xB0u   /* pointer to the part that is shown, 65536 = 1 */
#define ROW_SCALE 0xBCu  /* how it was made smaller on the sensor: x, y, over x, over y */
#define ZOOMED 58982u    /* below 0.9 the zoom makes the crop; above it a larger picture from the sensor does */
#define ALIKE 2u         /* half points of 8K: normal 4K shows 2867 x 1511, 4K HQ 2868 x 1512 */
#define HQ_AHEAD 6u      /* 4K HQ stands so far behind normal 4K of the same format: 9 and 15 (17:9), 12 and 18 (16:9) */
#define HQ_PERIOD 30000u /* us: 4K HQ has at most 30 pictures a second */
/* CANON_GUI_SETTINGS */
#define AT_EXPOSURE 0x1F8u
#define EXPOSURE_MOVIE 0x14u
#define AT_MOVIE 0x214u

/* Canon's record of a task, and its stack, which grows down to its start and was filled with one number when the task was made */
#define TASK_STACK 0x1Cu
#define TASK_STACK_BYTES 0x20u
#define TASK_NAME 0x24u
#define STACK_BYTES_MOST 0x10000u
#define STACK_NEEDS 280u /* bytes that the hook may take: STACK_MOST in tools/calm_edges.py */
#define STACK_SPARE 256u /* that are left below it, for an interrupt */

struct lens { uint32_t number, state, why, focal, measured; };
static struct {
    struct lens lens;
    struct ce_conditions next;
    uint32_t ticks, looked, table, settles, trouble; /* trouble: looks in a row with a reason */
    uint32_t waits;                                  /* looks in a row in which a change by REC was not good yet */
    uint32_t period, measured, whole, restart, frame, time, canon_period;
    uint32_t task, stack;                            /* Canon's task as we saw it last, and the start of its stack */
    uint32_t unchosen; /* ticks since it was chosen last, up to SETTLES */
    uint32_t chosen, movie, passes, passed; /* passes: since when the reason may last only a moment */
    uint32_t maybe, since, said, left, event, event_left, event_clip, live; /* the line: what it would say and since when; what it says and for how long */
#if CE_LOG
    uint32_t event_misses;
    uint32_t begun; /* recordings that the hook had counted when none was running */
#endif
    char text[CE_LINE_MOST + 1u];
} W;
/* The first mode of each group of three (Off, On, Enhanced) in which Canon's Digital IS works. RAW and HDR modes have no such group */
static const uint8_t groups[] DATA = {0u, 3u, 7u, 10u, 13u, 16u, 19u, 22u, 25u, 29u, 32u, 35u, 39u, 42u, 45u};

/* ---- the lens ---- */
CODE uint32_t ce_lens_state(void)
{
    uint32_t state = CE_READ(CANON_LENS_SHARES) ? CE_LENS_SHARES : 0u;
    const uint32_t target = CE_READ(CANON_LENS_TARGET), moves = CE_READ(CANON_LENS_MOVES);
    state |= CE_READ(CANON_LENS_DATA) >> 20 & 1u ? CE_LENS_STABILIZER : 0u;
    state |= CE_READ(CANON_LENS_SWITCH) ? CE_LENS_SWITCH : 0u;
    state |= ce_byte(CANON_LENS_READY, 0u) ? CE_LENS_READY : 0u;
    /* a stabilizer that says neither where it stands nor where it wants to go gets no bending from Canon */
    state |= !(state & CE_LENS_STABILIZER) || target || moves ? CE_LENS_BENDS : 0u;
    return state | (CE_READ(CANON_LENS_TOLD + 4u) & 4u) << 8; /* it is told to correct its edges by itself */
}

CODE static uint32_t letter(uint32_t at)
{
    const uint32_t place = AT_NAME + at;
    return ce_byte(CANON_LENS_DATA + (place & ~3u), place & 3u);
}

/* Does the name of the lens have this word at any place? "word" in capitals; the name may have small letters */
CODE static uint32_t name_has(const char *word)
{
    const uint32_t length = ce_byte(CANON_LENS_DATA + ((AT_NAME - 1u) & ~3u), (AT_NAME - 1u) & 3u);
    for (uint32_t at = 0u; at < length && at < NAME_BYTES; ++at) {
        uint32_t n = 0u;
        while (word[n] && at + n < length && at + n < NAME_BYTES) {
            uint32_t is = letter(at + n);
            is = is >= 'a' && is <= 'z' ? is - 32u : is;
            if (is != (uint8_t)word[n])
                break;
            ++n;
        }
        if (!word[n])
            return 1u;
    }
    return 0u;
}

CODE static uint32_t focal_ok(uint32_t focal) { return focal && focal <= FOCAL_MOST; }

static const char fisheye[] DATA = "FISHEYE", tilts[] DATA = "TS-E", tilts_rf[] DATA = "TS-R", measured[] DATA = "RF35MM F1.8";
/* What speaks against own words with this lens */
CODE static uint32_t lens_judge(uint32_t state, uint32_t focal)
{
    const uint32_t mount = CE_READ(CANON_LENS_DATA + AT_MOUNT) >> 24;
    if (!ce_lens_there() || !(CE_READ(CANON_LENS_DATA) & 0xFFu))
        return CE_WHY_NO_DATA;
    if (CE_READ(CANON_LENS_DATA + AT_SPECIAL) & 0xFFFF00u)
        return CE_WHY_TWO_PICTURES;
    if (name_has(fisheye))
        return CE_WHY_FISHEYE;
    if (name_has(tilts) || name_has(tilts_rf))
        return CE_WHY_SHIFT;
    if ((mount && mount != 3u) || (state & (CE_LENS_SHARES | CE_LENS_STABILIZER)) == CE_LENS_SHARES)
        return CE_WHY_UNCLEAR;
    /* Canon keeps the focal length of the lens before when a lens says 0, so what the lens itself says must be good too */
    if (!focal_ok(focal) || !focal_ok(CE_READ(CANON_LENS_LIVE + LIVE_FOCAL) & 0xFFFFu))
        return CE_WHY_FOCAL;
    if ((state & CE_LENS_SHARES) && !(state & CE_LENS_READY))
        return CE_WHY_LENS_STARTS;
    if ((state & CE_LENS_STABILIZER) && !(state & CE_LENS_SWITCH))
        return CE_WHY_SWITCH;
    if (!(state & CE_LENS_BENDS))
        return CE_WHY_NO_BEND;
    return state & CE_LENS_TOLD ? CE_WHY_LENS_BENDS : CE_WHY_NONE;
}

CODE static void lens_read(struct lens *lens)
{
    lens->number = ce_lens_number();
    lens->state = ce_lens_state();
    lens->focal = CE_READ(CANON_LENS_FOCAL);
    lens->why = lens_judge(lens->state, lens->focal);
    lens->measured = lens->focal == MEASURED_FOCAL && (lens->state & CE_LENS_SHARES) && name_has(measured);
}

/* ---- the size of the picture ---- */
CODE static uint32_t rom_ok(uint32_t address) { return !(address & 3u) && address - ROM <= ROM_ROOM; }
CODE static uint32_t row_of(uint32_t drive)
{
    const uint32_t row = CE_READ(CANON_MOVIE_ROWS + 4u * drive);
    return rom_ok(row) ? row : 0u;
}

/* The part that is shown, 65536 = all */
CODE static uint32_t part_of(uint32_t row, uint32_t drive)
{
    const uint32_t zoom = CE_READ(row + ROW_ZOOM), part = rom_ok(zoom) ? CE_READ(zoom) : 0u, off = row_of(drive - 2u);
    if (part < 0x4000u || part > 0x10000u)
        return 0u;
    if (part < ZOOMED)
        return part;
    const uint32_t width = CE_READ(row + ROW_WIDTH) + 1u, first = off ? CE_READ(off + ROW_WIDTH) + 1u : 0u;
    return first >= 640u && first <= width && width <= 8192u ? calm_edges_divide(first << 16, width) : 0u;
}

/* 1: Canon's Digital IS works in this movie mode and both sizes are known. Else they are 0 */
CODE uint32_t ce_area_find(uint32_t drive, uint32_t *source, uint32_t *output)
{
    uint32_t group = 0u, good = 1u;
    while (group < sizeof groups && groups[group] + 2u != drive)
        ++group;
    const uint32_t row = group < sizeof groups && drive < DRIVES ? row_of(drive) : 0u, part = row ? part_of(row, drive) : 0u;
    source[0] = source[1] = output[0] = output[1] = 0u;
    if (!part)
        return 0u;
    for (uint32_t a = 0u; a < 2u && good; ++a) {
        const uint32_t side = CE_READ(row + ROW_WIDTH + 4u * a) + 1u, smaller = CE_READ(row + ROW_SCALE + 4u * a), over = CE_READ(row + ROW_SCALE + 8u + 4u * a);
        good = side >= 640u && side <= 8192u && smaller && smaller <= over && over <= 0x4000u;
        if (!good)
            break;
        source[a] = calm_edges_divide(side * over, smaller) / 2u;
        output[a] = (source[a] * (part >> 2)) >> 14;
        good = source[a] <= 4096u && output[a] >= 320u;
    }
    if (!good)
        source[0] = source[1] = output[0] = output[1] = 0u;
    return good;
}

/* Normal 4K and 4K HQ of the same format with Digital IS on Enhanced. 0: another mode */
CODE static uint32_t partner_of(uint32_t drive)
{
    if (drive == 9u || drive == 12u)
        return drive + HQ_AHEAD;
    return drive == 15u || drive == 18u ? drive - HQ_AHEAD : 0u;
}

/* The other one of the two when it has the same picture, else 0. The shown part becomes the larger one of both, so that the corners are safe in either */
CODE static uint32_t other_drive_find(uint32_t drive, const uint32_t *source, uint32_t *output)
{
    uint32_t its_source[2], its_output[2];
    const uint32_t partner = partner_of(drive);
    if (!partner || !source[0] || !ce_area_find(partner, its_source, its_output))
        return 0u;
    for (uint32_t a = 0u; a < 2u; ++a)
        if (its_source[a] != source[a] || its_output[a] + ALIKE - output[a] > 2u * ALIKE)
            return 0u;
    for (uint32_t a = 0u; a < 2u; ++a)
        output[a] = output[a] > its_output[a] ? output[a] : its_output[a];
    return partner;
}

CODE uint32_t ce_mode_fits(const struct ce_conditions *now, uint32_t mode)
{
    if (mode == now->mode)
        return CE_FITS;
    if (!now->other_drive || mode != (now->other_drive << 8 | (now->mode & 0xFFu)))
        return CE_FITS_NOT;
    return now->period >= HQ_PERIOD ? CE_FITS_PARTNER : CE_FITS_NOT;
}

/* .period is the one that agrees with our own measurement. Canon's number of the look before counts only when it does so too: that one may have been
 * wrong already, and a wrong number that stays must not prove itself */
CODE uint32_t ce_rate_fits(const struct ce_conditions *now)
{
    const uint32_t canon = CE_READ(CANON_DIGITAL_IS_PERIOD);
    return ce_near(canon, now->period, 5u) || (ce_near(now->canon_period, now->period, 5u) && ce_near(canon, now->canon_period, 6u));
}

/* ---- the time from picture to picture ---- */

/* Our own measurement, from the times at which Canon reads the angle: right in every movie mode, but it wavers. 1: there is one */
CODE static uint32_t period_measure(void)
{
    const uint32_t frame = ce_shared.read_frame;
    CE_BARRIER(); /* the hook wrote the time before the number */
    const uint32_t time = ce_shared.read_time, pictures = frame - W.frame;
    CE_BARRIER();
    if (frame != ce_shared.read_frame)
        return 0u; /* the time may be the one of the next picture already */
    if (!W.restart && pictures < PERIOD_FIRST)
        return W.whole;
    const uint32_t period = !W.restart && pictures <= 2u * PERIOD_WHOLE ? calm_edges_divide(time - W.time, pictures) : 0u;
    const uint32_t good = period >= PERIOD_LEAST && period <= PERIOD_MOST;
    if (good && (pictures >= PERIOD_WHOLE || !W.whole))
        W.measured = period;
    W.whole = good && (W.whole || pictures >= PERIOD_WHOLE);
    if (!good || pictures >= PERIOD_WHOLE) {
        W.restart = 0u;
        W.frame = frame;
        W.time = time;
    }
    return good;
}

/* The size of each turn hangs on it, so Canon's own exact number is taken. But it may be behind, so it has to agree with our measurement */
CODE static void period_find(uint32_t again)
{
    const uint32_t canon = CE_READ(CANON_DIGITAL_IS_PERIOD);
    W.restart |= again || !ce_near(canon, W.canon_period, 6u);
    W.canon_period = canon;
    if (period_measure())
        W.period = canon <= PERIOD_MOST && ce_near(canon, W.measured, W.whole ? 5u : 3u) ? canon : W.measured;
}

/* ---- the stack of Canon's task ---- */
CODE static uint32_t ram(uint32_t address) { return address >= 0x1000u && address < 0x40000000u && !(address & 3u); }

CODE static uint32_t is_eis(uint32_t name)
{
    static const char eis[4] DATA = "EIS";
    if (!ram(name & ~3u) && name - ROM > ROM_ROOM)
        return 0u;
    for (uint32_t i = 0u; i < sizeof eis; ++i)
        if (ce_byte((name + i) & ~3u, (name + i) & 3u) != (uint8_t)eis[i])
            return 0u;
    return 1u;
}

/* 0: the hook was not called yet, or these numbers do not belong together. Else the start of the stack */
CODE static uint32_t stack_find(struct ce_stack *stack)
{
    const uint32_t task = ce_shared.task, deepest = ce_shared.deepest;
    stack->bytes = stack->free = stack->never = 0u;
    if (!deepest || !ram(task) || !is_eis(CE_READ(task + TASK_NAME)))
        return 0u;
    const uint32_t start = CE_READ(task + TASK_STACK), bytes = CE_READ(task + TASK_STACK_BYTES);
    const uint32_t other = task == W.task && start != W.stack; /* Canon has made its task anew: the place belongs to the stack before */
    W.task = task;
    W.stack = start;
    if (other || !ram(start) || bytes > STACK_BYTES_MOST || deepest - start >= bytes) {
        ce_shared.deepest = 0u; /* the hook finds it again with the next picture */
        return 0u;
    }
    stack->bytes = bytes;
    stack->free = deepest - start;
    return start;
}

CODE void ce_stack_read(struct ce_stack *stack)
{
    const uint32_t start = stack_find(stack);
    while (start && stack->never < stack->bytes && CE_READ(start + stack->never) == CANON_KERNEL_STACK_FILL)
        stack->never += 4u;
}

/* ---- the conditions ---- */
/* Canon's table in the program of the stabilizer: for each step what is left of the angle after 1/4000 s, 65536 = all. 1 good, 2 another one */
CODE static void table_read(void)
{
    uint32_t before = 0xFFFFu;
    W.table = 2u;
    for (uint32_t i = 0u; i < CE_STEPS; ++i) {
        const uint32_t left = CE_READ(CANON_DIGITAL_IS_LEAKS + 4u * i) & 0xFFFFu;
        if (left > before || !left || (!i && left != 0xFFFFu))
            return;
        before = left;
        ce_shared.loss[i] = (uint16_t)(0x10000u - left);
    }
    W.table = 1u;
}

/* Into the oldest of four places, so a hook that is reading one of them is not disturbed */
CODE static void conditions_give(void)
{
    const uint32_t now = ce_shared.current, at = (now + 1u) & 3u, number = ce_shared.conditions[now].number + 1u;
    volatile uint32_t *to = (volatile uint32_t *)&ce_shared.conditions[at];
    const uint32_t last = sizeof(struct ce_conditions) / 4u - 1u; /* .again */
    W.next.number = number ? number : 1u;
    to[last] = 0u;
    CE_BARRIER();
    for (uint32_t i = 0u; i < last; ++i)
        to[i] = ((const volatile uint32_t *)&W.next)[i];
    CE_BARRIER();
    to[last] = W.next.number;
    CE_BARRIER();
    ce_shared.current = at;
}

/* Everything that the hook compares is passed on, or it would keep Canon's words for ever. The time may waver by less than a hundredth */
CODE static uint32_t conditions_same(void)
{
    const struct ce_conditions *now = &ce_shared.conditions[ce_shared.current], *next = &W.next;
    uint32_t other = !now->number || !ce_near(now->period, next->period, 7u) || !ce_near(now->canon_period, next->canon_period, 7u);
    other |= (now->why ^ next->why) | (now->lens ^ next->lens) | (now->state ^ next->state) | (now->strength ^ next->strength) | (now->focal ^ next->focal);
    other |= (now->mode ^ next->mode) | (now->rated ^ next->rated) | (now->own ^ next->own) | (now->keep ^ next->keep);
    other |= (now->task ^ next->task) | (now->floor ^ next->floor) | (now->other_drive ^ next->other_drive);
    for (uint32_t a = 0u; a < 2u; ++a)
        other |= (now->source[a] ^ next->source[a]) | (now->output[a] ^ next->output[a]);
    return !other;
}

CODE static uint32_t why_of(uint32_t known)
{
    if (W.table != 1u)
        return CE_WHY_TABLE;
    if (!W.next.floor)
        return CE_WHY_STACK;
    if (!ce_sensors_on())
        return CE_WHY_SENSORS;
    if (W.lens.why)
        return W.lens.why;
    if (CE_READ(CANON_DIGITAL_IS) != CE_ENHANCED)
        return CE_WHY_NOT_ENHANCED;
    if (!W.chosen)
        return CE_WHY_NOT_CHOSEN;
    return known ? CE_WHY_NONE : CE_WHY_MOVIE_MODE;
}

/* May the hook calculate in this task, and how deep may its stack be then? The hook compares both in each call */
CODE static void stack_allow(struct ce_conditions *next)
{
    struct ce_stack stack;
    const uint32_t task = ce_shared.task, start = stack_find(&stack), floor = start + STACK_NEEDS + STACK_SPARE, place = ce_shared.place;
    const uint32_t enough = start && place >= floor && place - start < stack.bytes && task == ce_shared.task;
    next->task = enough ? task : 0u;
    next->floor = enough ? floor : 0u;
}

#if CE_LOG
struct ce_sleep ce_sleep;
CODE static void sleep_follow(void)
{
    const uint32_t on = ce_sensors_on(), now = ce_clock();
    if (W.ticks == 1u)
        ce_sleep.started = now;
    if (!on && ce_sleep.awake) {
        ++ce_sleep.times;
        ce_sleep.from = now;
    }
    if (!on)
        ce_sleep.until = now;
    ce_sleep.awake = on;
}

struct ce_change ce_change;
/* "waited": looks before this one. "odd": Canon's time between two pictures, when it does not fit now */
CODE static void change_note(uint32_t state, uint32_t waited, uint32_t odd)
{
    const uint32_t number = CE_READ(CANON_RECORDING_STATE) ? W.begun + 1u : 0u; /* the hook counts it only with its first picture */
    struct ce_change *c = &ce_change;
    if (number && number == c->number && c->state >= CE_CHANGE_ACCEPTED)
        return; /* the camera changes back while the clip ends */
    c->state = state;
    c->number = number;
    c->looks = waited + (state == CE_CHANGE_WAITS);
    c->odd = odd ? odd : waited ? c->odd : 0u;
}
#endif

/* The movie mode that counts from this look on; "next" has the one of the look before. A change by REC that is not good yet keeps the old one:
 * the picture is the same, and Canon changes recorder, movie mode and picture rate one after the other. After half a second it is another mode */
CODE static uint32_t mode_find(struct ce_conditions *next, uint32_t *broke)
{
    const uint32_t mode = ce_mode(), fits = ce_mode_fits(next, mode), waited = W.waits;
    W.waits = 0u;
#if CE_LOG
    if (fits == CE_FITS_NOT)
        change_note(CE_CHANGE_REFUSED, waited, 0u);
    else if (fits == CE_FITS && ce_change.state == CE_CHANGE_WAITS)
        ce_change.state = CE_CHANGE_NONE; /* it went back before it was decided */
#endif
    if (fits == CE_FITS_NOT)
        *broke |= CE_BROKE_MODE;
    if (fits != CE_FITS_PARTNER)
        return mode;
    const uint32_t clip = CE_READ(CANON_RECORDING_STATE) || ce_shared.clip, rate = ce_rate_fits(next);
#if CE_LOG
    change_note(clip && rate ? CE_CHANGE_ACCEPTED : waited < WAITS ? CE_CHANGE_WAITS : CE_CHANGE_REFUSED, waited, rate ? 0u : CE_READ(CANON_DIGITAL_IS_PERIOD));
#endif
    if (clip && rate)
        return mode;
    if (waited < WAITS) {
        W.waits = waited + 1u;
        return next->mode;
    }
    *broke |= (clip ? 0u : CE_BROKE_NO_REC) | (rate ? 0u : CE_BROKE_RATE);
    return mode;
}

CODE static void conditions_find(void)
{
    struct ce_conditions *next = &W.next;
    struct lens lens;
    lens_read(&lens);
    uint32_t other = (lens.number ^ W.lens.number) | (lens.measured ^ W.lens.measured) ? CE_BROKE_LENS : 0u;
    const uint32_t mode = mode_find(next, &other), known = ce_area_find(mode >> 8, next->source, next->output); /* the sizes hang on the mode alone */
    W.lens.number = lens.number, W.lens.state = lens.state, W.lens.why = lens.why, W.lens.focal = lens.focal, W.lens.measured = lens.measured;
    if (W.waits)
        W.restart = 1u; /* no number of a camera that changes just now */
    else
        period_find(other || mode != next->mode);
    if (mode != next->mode)
        next->before = next->mode;
    next->other_drive = other_drive_find(mode >> 8, next->source, next->output);
    next->canon_period = W.canon_period;
    stack_allow(next);
    uint32_t why = why_of(known);
    const uint32_t speaks = why && why != CE_WHY_SENSORS; /* sleeping sensors change nothing in the picture */
    W.trouble = !speaks ? 0u : W.trouble < TROUBLE ? W.trouble + 1u : W.trouble;
    if (W.trouble == TROUBLE)
        other |= CE_BROKE_REASON;
    if (other) {
        W.settles = SETTLES;
#if CE_LOG
        ce_change.broke = other;
        ce_change.broke_at = ce_clock();
#endif
    }
    if (W.settles && !speaks)
        why = CE_WHY_SETTLES;
    next->why = why;
    next->lens = lens.number;
    next->state = lens.state & CE_LENS_COUNTS;
    next->strength = lens.measured ? CALM_EDGES_LENS_RF35_F18 : CALM_EDGES_LENS_OTHER;
    next->focal = lens.measured ? lens.focal : 0u;
    next->mode = mode;
    next->period = W.period;
    next->rated = W.period >= RATED_US;
}

/* ---- the line on the screen ---- */
CODE static uint32_t movie(void)
{
    const uint32_t p = CE_READ(CANON_GUI_SETTINGS);
    return p >= 0x1000u && p < 0x80000000u && !(p & 3u) && (CE_READ(p + AT_EXPOSURE) == EXPOSURE_MOVIE || CE_READ(p + AT_MOVIE) == 1u);
}

struct says { char text[27]; };
static const struct says reasons[CE_WHYS] DATA = {
    [CE_WHY_NONE] = {""}, [CE_WHY_NO_DATA] = {"The lens gives no data"}, [CE_WHY_TWO_PICTURES] = {"Lens makes two pictures"},
    [CE_WHY_FISHEYE] = {"A fisheye bends lines"}, [CE_WHY_SHIFT] = {"The lens can be shifted"}, [CE_WHY_UNCLEAR] = {"Lens data do not fit"},
    [CE_WHY_FOCAL] = {"Focal length not known"}, [CE_WHY_LENS_STARTS] = {"The lens is not ready"}, [CE_WHY_SWITCH] = {"IS switch of lens is off"},
    [CE_WHY_LENS_BENDS] = {"Lens corrects the edges"}, [CE_WHY_NO_BEND] = {"Canon does not bend here"}, [CE_WHY_NOT_ENHANCED] = {"Digital IS not Enhanced"},
    [CE_WHY_NOT_CHOSEN] = {"It is not chosen"},
    [CE_WHY_MOVIE_MODE] = {"Not in this movie mode"}, [CE_WHY_SENSORS] = {"Motion sensors are off"}, [CE_WHY_TABLE] = {"Canon table is different"},
    [CE_WHY_STACK] = {"Task has too little stack"},
    [CE_WHY_SETTLES] = {"Lens or mode just changed"}, [CE_WHY_RANGE] = {"Focal length not covered"}, [CE_WHY_WORKER] = {"The camera was too busy"},
    [CE_WHY_OTHER_LENS] = {"Another lens was put on"}, [CE_WHY_OTHER_MODE] = {"The movie mode changed"}, [CE_WHY_THROUGH] = {"Digital IS does nothing"},
    [CE_WHY_CANON_FADES] = {"Canon fades or holds it"}, [CE_WHY_NO_ANGLE] = {"Pictures without angle"}, [CE_WHY_STEP] = {"Leak step out of range"},
    [CE_WHY_WORDS] = {"Canon numbers different"}, [CE_WHY_RATE] = {"No rate for this picture"}, [CE_WHY_WAITED] = {"Angle not good enough"},
    [CE_WHY_BENT] = {"Bent too far for too long"},
};
CODE const char *ce_why_text(uint32_t why) { return reasons[why < CE_WHYS ? why : (uint32_t)CE_WHY_UNCLEAR].text; }

CODE static uint32_t add(uint32_t at, const char *text)
{
    while (*text && at < CE_LINE_MOST)
        W.text[at++] = *text++;
    W.text[at] = '\0';
    return at;
}

/* What is there to say of Calm Edges now? 0: nothing. Else a bit for "there is", whose words, whether they are only calculated, and the reason */
CODE static uint32_t state_find(void)
{
    uint32_t why = W.next.why;
    const uint32_t passes = why == CE_WHY_SETTLES || why == CE_WHY_SENSORS || why == CE_WHY_STACK; /* that one until the first picture has come */
    if (!passes || !W.passes || !W.chosen)
        W.passed = W.ticks;
    W.passes = passes;
    if (!W.chosen || !W.movie)
        return 0u;
    if (passes && W.ticks - W.passed < PASSING)
        return W.maybe;
    if (!why && !calm_edges_strength_find(W.next.strength, W.lens.focal).own)
        why = CE_WHY_RANGE;
    return 0x80000000u | (why == CE_WHY_RANGE && W.lens.focal < SHORTEST ? 0x400u : 0u) | (W.lens.measured ? 0u : 0x200u) | (W.next.own ? 0x100u : 0u) | why;
}

static const char off[] DATA = "Calm Edges off: ", on[] DATA = "Calm Edges on", calculated[] DATA = " (calculated)", below[] DATA = "below 14 mm",
                  above[] DATA = "above 50 mm";
#if CE_LOG
static const char next_clip[] DATA = "Next clip: ", canons[] DATA = "Canon, Calm Edges off", saving[] DATA = "Saving log, leave camera on",
                  waits[] DATA = "Log waits: no SD card";
struct event_says { char text[36]; };
static const struct event_says events[] DATA = {
    [CE_EVENT_SAVED] = {"Log saved: "}, [CE_EVENT_SHORT] = {"No log, too short"}, [CE_EVENT_MISSED] = {"No log"},
    [CE_EVENT_GONE] = {"Log not saved: SD card taken out"}, [CE_EVENT_FULL] = {"Log not saved: SD card is full"},
    [CE_EVENT_ERROR] = {"Log not saved: SD card error"}, [CE_EVENT_NAMES] = {"Log not saved: 999 logs on card"},
};
#endif

#if CE_LOG
CODE static uint32_t add_number(uint32_t at, uint32_t left)
{
    char digit[11];
    uint32_t n = 10u;
    digit[n] = '\0';
    for (; left; left = calm_edges_divide(left, 10u))
        digit[--n] = (char)('0' + (left - 10u * calm_edges_divide(left, 10u)));
    return add(at, digit + n);
}

/* With the number of the recording, counted from the start of the camera: the one before it may still be on its way to the card */
CODE static void event_write(void)
{
    uint32_t at = add(0u, events[W.event].text);
    if (W.event == CE_EVENT_SAVED) {
        ce_log_name(W.text + at, ce_log_number());
        while (W.text[at])
            ++at;
    }
    if (W.event == CE_EVENT_MISSED && W.event_misses > 1u) { /* more of them while another line stood there */
        at = add(add_number(add(at, " for "), W.event_misses), " clips");
        if (W.event_clip)
            (void)add_number(add(at, ", the last is clip "), W.event_clip);
        return;
    }
    if (W.event_clip)
        (void)add_number(add(at, ", clip "), W.event_clip);
    else
        (void)add(at, " for this clip");
}
#endif

CODE static void state_write(uint32_t key)
{
    const uint32_t why = key & 0xFFu;
    uint32_t at = 0u;
    if (why) {
        at = add(at, off);
        (void)add(at, why != CE_WHY_RANGE ? ce_why_text(why) : key & 0x400u ? below : above);
        return;
    }
#if CE_LOG
    at = add(at, next_clip);
    if (!(key & 0x100u)) {
        (void)add(at, canons);
        return;
    }
#endif
    at = add(at, on);
    if (key & 0x200u)
        (void)add(at, calculated);
}

/* Each new state is said once. Its time counts only while it can be read: chosen in the menu, it waits for the live picture */
CODE static void state_step(void)
{
    const uint32_t key = state_find();
    if (key != W.maybe) {
        W.maybe = key;
        W.since = W.ticks;
    }
    if (!key || (key != W.said && W.ticks - W.since >= STEADY)) {
        W.said = key;
        W.left = key ? READ : 0u;
    }
}

CODE static void line_step(void)
{
    uint32_t *left = 0;
    W.text[0] = '\0';
#if CE_LOG
    if (W.event_left) {
        left = &W.event_left;
        event_write();
    } else if (ce_log_doing() == CE_DOING_WRITES || (W.chosen && ce_log_doing() == CE_DOING_WAITS))
        (void)add(0u, ce_log_doing() == CE_DOING_WAITS ? waits : saving);
    else
#endif
    if (W.left) {
        left = &W.left;
        state_write(W.said);
    }
    if (ce_screen_step(W.text) && left)
        --*left;
}

#if CE_LOG
/* What has happened to a log is said first. After it, and when the live picture comes back, the line says once more whose clip is next */
CODE static void log_step(void)
{
    const uint32_t event = ce_log_step(W.chosen && W.movie, W.event_left), live = ce_screen_live();
    if (event) {
        W.event = event;
        W.event_clip = ce_log_clip();
        W.event_misses = ce_log_misses();
        W.event_left = READ;
    }
    if (event || (live && !W.live))
        W.left = W.said ? READ : 0u;
    W.live = live;
    W.next.own = ce_log_own();
    W.next.keep = W.chosen;
}
#endif

/* 1: Calm Edges is not chosen, and long enough for our last word to have gone out softly. Then lens and movie mode need no look, and the hooks rest. When it
 * is chosen again all of it is looked at at once, and what was found settles as after any change */
CODE static uint32_t rest_find(void)
{
#if CE_LOG
    return 0u; /* the log counts all recordings, and it must not begin in the middle of one */
#else
    if (W.chosen) {
        W.unchosen = 0u;
        if (ce_shared.rests) {
            W.settles = SETTLES;
            W.restart = 1u;
            W.looked = W.ticks - LOOK;
        }
        return 0u;
    }
    W.unchosen += W.unchosen < SETTLES;
    return W.unchosen == SETTLES;
#endif
}

CODE void calm_edges_step(void)
{
    if (!root_mod_active())
        return;
    ++W.ticks;
    ce_shared.alive = ce_clock();
    ce_shared.clip = CE_READ(CANON_RECORDING_STATE) ? CLIP : ce_shared.clip - !!ce_shared.clip;
    if (W.settles)
        --W.settles;
    ce_symbol_step();
    ce_keep_step();
    ce_shared.chosen = W.chosen = ce_choice_read() && CE_READ(CANON_DIGITAL_IS) == CE_ENHANCED;
    W.movie = movie();
#if CE_LOG
    sleep_follow();
    if (!CE_READ(CANON_RECORDING_STATE)) {
        if (ce_change.number == ce_clip.begun + 1u)
            ce_change.number = 0u; /* REC was broken off before its first picture: its change is not the one of the next clip */
        W.begun = ce_clip.begun;
    }
    log_step();
#else
    W.next.own = 1u;
#endif
    const uint32_t rests = rest_find();
    if (!rests && W.ticks - W.looked >= LOOK) {
        W.looked = W.ticks;
        if (W.table != 1u)
            table_read();
        conditions_find();
    }
    if (!W.looked)
        return; /* nothing has been looked at yet */
    if (!rests && !conditions_same())
        conditions_give();
    CE_BARRIER(); /* the hooks begin again only with conditions of now */
    ce_shared.rests = rests;
    state_step();
    line_step();
}
