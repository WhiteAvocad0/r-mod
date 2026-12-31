/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges, the part on Canon's task EIS (calm_edges_camera.h). Two calls for each movie picture: when Canon has read its angle, and when
 * the 12 words for the picture unit are ready. The task has 1 KB of stack, so what a picture needs stands in static memory, and the steps
 * are functions of their own that end before the next begins (noinline). How deep the stack is here is told to the worker, and nothing is
 * calculated before that has found enough room. Nothing here waits or uses a file. */
#include "calm_edges_camera.h"
#include "calm_edges_part.h"

#define NOINLINE __attribute__((noinline))
#define HELD_UP_US 500000u /* the worker comes every 20 ms; Canon's work on a card may hold it up for some 100 ms */
#define WAITING 4u         /* pictures that may be between angle and words at the same time; a power of 2 */
#define ODD_MOST 3u        /* pictures: so long Canon's time between two pictures may be wrong when REC changes the movie mode */
#define AXIS_STATE 0x0Cu   /* in Canon's record of an output axis: 0 off, 1 runs, 2 starts, 3 ends, 4 tripod, 5 leaves the tripod */
#define AXIS_RUNS 1u
#define LIMIT_CANON 26     /* counts: as far as Canon's own words go at 35 mm without movie cropping */
/* In the memory of the sensors, CANON_MOTION_BLOCK */
#define AT_ORDER 0x40u     /* not 0: a new mean is ordered and not there yet */
#define AT_ADJUSTMENT 0x50u /* of the factory, 0.01 degree/s, up/down, +2 left/right */
#define AT_MEAN 0xE4u      /* mean turning rate of the picture, left/right, +4 up/down, 1600 = 1 degree/s */
#define AT_STEPS 0xFCu     /* step of the leak up/down, +2 left/right */
#define AT_ZERO 0x240u     /* zero point that the controller has learned, 1144 = 1 degree/s, up/down, +2 left/right */
#define AT_SHARE_UP 0x278u /* part of the body, low half; */
#define AT_SHARE_SIDE 0x288u /* high half */
#define RATE_FACTOR 46850u /* 1/65536: from 1600 to 1144 for a degree/s, Canon's number */
#define ZERO_MOST 2288     /* 2 degree/s: farther away it is no zero point */
#define RATE_MOST 640000   /* 400 degree/s, where the gyro ends */
#define PERIOD_RATED 16000u /* us: RATED_US of the worker, faster than that the mean turning rate is not used */
#define PERIOD_LEAST 4000u /* us, the shortest that the calculation takes */
#define LATE_US 1000u      /* from the angle to the words: below it Canon's task was late, and just then the new mean comes */

struct ce_shared ce_shared;
#if CE_LOG
struct ce_clip ce_clip;
#endif

enum { GOOD = 1u, ORDERED, CHANGED, FIRST, OLD, OTHER, LATE, TWO, BEYOND, FAR }; /* a reading of the mean; 0: none was read */
struct waiting { uint32_t known, frame, time, angle, steps; };
static struct {
    struct waiting waiting[WAITING];
    struct ce_conditions now;
    struct calm_edges calculation;
    struct calm_edges_strength strength;
    struct calm_edges_picture picture;
    struct calm_edges_words words;
    uint32_t focal, lens;          /* what .strength and .limit were found for */
    int32_t limit;
    uint32_t why, form, angled;    /* of this picture; .form 1: the 12 words are built as we know them */
    uint32_t time, steps;          /* when its angle was read, and the leak then */
    uint32_t position;             /* of the stabilizer in the lens */
    int32_t rate[2];               /* up/down, left/right, without the zero point */
    uint32_t quality, used;
    uint32_t period, fresh;        /* us since the picture before; us after its angle at which a mean may be the one of the next picture already */
    uint32_t odd;                  /* pictures in a row in the movie mode of the clip, but at another picture rate */
    uint32_t own, begin;
    uint32_t task, place;          /* who calls us, and how deep its stack is */
    uint32_t empty;                /* 1: we rest, and .calculation is cleared */
#if CE_LOG
    uint32_t clip, keeps, stops, canon;
#endif
} H;
static struct {                    /* the mean of the picture before */
    uint32_t frame, time, quality, left_out;
    uint32_t against; /* the number of Canon's that our clock has spoken against at the picture before, for the worker's. 0: none */
    int32_t rate[2], used[2];
} R;

CODE static uint32_t block(uint32_t at) { return CE_READ(CANON_MOTION_BLOCK + at); }
CODE static uint32_t pair(int32_t high, int32_t low) { return (uint32_t)high << 16 | ((uint32_t)low & 0xFFFFu); }
CODE static int32_t low_of(uint32_t two) { return (int16_t)(two & 0xFFFFu); }

CODE static inline void depth_note(void)
{
    const uint32_t place = CE_STACK_NOW(), task = CE_READ(CANON_KERNEL_CURRENT_TASK);
    if (task != ce_shared.task || !ce_shared.deepest || place < ce_shared.deepest)
        ce_shared.deepest = place;
    ce_shared.task = task;
    H.task = task;
    H.place = place;
}

/* The worker has found enough stack, but for one task and at another moment. So each call looks whether it holds for itself */
CODE static uint32_t stack_enough(void) { return H.now.floor && H.place >= H.now.floor && H.task == H.now.task; }

/* Takes what the worker has found out. 0: there is nothing, or it was changed while we copied; both mean Canon's words */
CODE static NOINLINE uint32_t conditions_copy(void)
{
    const struct ce_conditions *from = &ce_shared.conditions[ce_shared.current & 3u];
    CE_BARRIER();
    for (uint32_t i = 0u; i < sizeof H.now / 4u; ++i)
        ((volatile uint32_t *)&H.now)[i] = ((const volatile uint32_t *)from)[i];
    CE_BARRIER();
    return H.now.number && H.now.number == H.now.again && *(const volatile uint32_t *)&from->again == H.now.number;
}

/* ---- the angle ---- */
CODE static NOINLINE void angle_give(uint32_t frame, uint32_t angle, uint32_t steps)
{
    const uint32_t side = steps >> 16, up = steps & 0xFFFFu;
    struct calm_edges_angle a = {.frame = frame, .known = 0u, .angle = {(int32_t)angle >> 16, low_of(angle)}, .leak = {0u, 0u}};
    if (side < CE_STEPS && up < CE_STEPS) {
        a.leak[CALM_EDGES_YAW] = ce_shared.loss[side];
        a.leak[CALM_EDGES_PITCH] = ce_shared.loss[up];
        a.known = a.leak[CALM_EDGES_YAW] && a.leak[CALM_EDGES_PITCH];
    }
    calm_edges_angle_keep(&H.calculation, &a);
}

/* Hook at PreRead: Canon has just read the angle of the stabilizer for this picture */
CODE void calm_edges_angle_receive(uint32_t frame, int32_t up, int32_t side)
{
    if (ce_shared.rests)
        return;
    depth_note();
    struct waiting *to = &H.waiting[frame & (WAITING - 1u)];
    to->known = ce_sensors_on();
    if (!to->known)
        return;
    to->frame = frame;
    to->time = ce_clock();
    to->angle = pair((int16_t)side, (int16_t)up);
    to->steps = block(AT_STEPS);
    angle_give(frame, to->angle, to->steps);
    ce_shared.read_time = to->time;
    CE_BARRIER(); /* the time before its number; reader: calm_edges_worker.c */
    ce_shared.read_frame = frame;
}

CODE static void angle_find(uint32_t frame)
{
    struct waiting *from = &H.waiting[frame & (WAITING - 1u)];
    H.angled = from->known && from->frame == frame;
    from->known = 0u; /* the same number again has no new angle; the calculation keeps the old one */
    H.time = H.angled ? from->time : 0u;
    H.steps = H.angled ? from->steps : 0u;
}

/* ---- the mean turning rate ----
 * The controller adds up its gyro 8000 times a second and hands out the mean once for each picture. Nothing says which picture it belongs to.
 * So it counts only when it is a new one, was read in good time, and we had looked at the picture before too. */
CODE static int32_t rate_convert(int32_t mean) /* as Canon does it: the size is rounded down */
{
    const uint32_t size = mean < 0 ? 0u - (uint32_t)mean : (uint32_t)mean;
    const int32_t rate = (int32_t)((uint64_t)size * RATE_FACTOR >> 16);
    return mean < 0 ? -rate : rate;
}

CODE static uint32_t same(const int32_t *a, const int32_t *b) { return a[0] == b[0] && a[1] == b[1]; }

CODE static uint32_t rate_place(uint32_t frame, const int32_t *mean)
{
    const uint32_t since = ce_clock() - H.time;
    if (frame == R.frame && same(mean, R.rate))
        return R.quality; /* Canon asks twice for the same picture */
    if (frame != R.frame + 1u || !R.quality || !R.time || !H.time)
        return FIRST;
    if (same(mean, R.rate) || same(mean, R.used)) /* Canon leaves out an order while its timer still runs */
        return OLD;
    if (since < LATE_US)
        return LATE;
    if (H.time - R.time + since >= H.fresh)
        return OTHER;
    return R.left_out ? TWO : GOOD;
}

/* The learned zero point, less what the factory adds, is taken off. 0: it cannot be right */
CODE static NOINLINE uint32_t rate_finish(const int32_t *mean)
{
    const uint32_t zero = block(AT_ZERO), adjustment = block(AT_ADJUSTMENT);
    uint32_t good = 1u;
    for (uint32_t axis = 0u; axis < 2u; ++axis) {
        const int32_t off = low_of(zero >> 16u * axis) - rate_convert(16 * low_of(adjustment >> 16u * axis));
        good &= off <= ZERO_MOST && off >= -ZERO_MOST;
        H.rate[axis] = rate_convert(mean[axis]) - off;
    }
    return good;
}

CODE static NOINLINE void rate_read(uint32_t frame)
{
    int32_t mean[2], again[2];
    uint32_t open = block(AT_ORDER), quality;
    mean[0] = (int32_t)block(AT_MEAN + 4u), mean[1] = (int32_t)block(AT_MEAN);
    again[0] = (int32_t)block(AT_MEAN + 4u), again[1] = (int32_t)block(AT_MEAN);
    open |= block(AT_ORDER); /* it goes back to 0 after both stand: 0 before and after, so they belong together */
    if (open)
        quality = ORDERED;
    else if (!same(mean, again))
        quality = CHANGED;
    else if ((uint32_t)mean[0] + RATE_MOST > 2u * RATE_MOST || (uint32_t)mean[1] + RATE_MOST > 2u * RATE_MOST)
        quality = BEYOND;
    else
        quality = rate_place(frame, mean);
    R.left_out = quality == OLD && R.quality != OTHER; /* one that was seen a picture too early and stays is no order left out */
    R.frame = frame, R.time = H.time, R.quality = quality;
    for (uint32_t axis = 0u; axis < 2u; ++axis) {
        R.rate[axis] = mean[axis];
        R.used[axis] = quality == GOOD ? mean[axis] : R.used[axis];
        H.rate[axis] = 0;
    }
    if (quality != BEYOND && !rate_finish(mean) && quality == GOOD)
        quality = FAR;
    H.quality = quality;
}

/* ---- the time from picture to picture ----
 * The mean covers the time since the picture before. The worker's number is that time as long as the picture rate stays, but it needs some pictures to measure a new one:
 * a clip at 60 pictures a second out of a standby at 30 would begin with turns twice as large as they were. So where Canon's number is another one, or our clock says
 * that the picture came much too early or late for the worker's, that number counts with which our clock agrees. When it agrees with none, Canon has read the angle early or late:
 * then the clock itself counts. What it says too much for this picture it says too little for the next one, so the sum of both turns is right.
 * A picture at 60 that comes 12 ms late looks as if it came at 30. So the clock speaks for the worker's number against Canon's only when it did so for the picture before too.
 * .fresh: so long after the angle of the picture before, the mean of the next picture may stand there already. In doubt the shorter time says when that one comes */
CODE static NOINLINE void period_find(uint32_t frame)
{
    const uint32_t canon = CE_READ(CANON_DIGITAL_IS_PERIOD), usual = H.now.period, known = H.time && R.time && frame == R.frame + 1u;
    const uint32_t since = known ? H.time - R.time : usual, clock = since < PERIOD_LEAST ? PERIOD_LEAST : since, against = R.against;
    uint32_t next = canon >= PERIOD_LEAST && canon < usual ? canon : usual, gap;
    if (frame != R.frame) /* Canon may ask twice for the same picture. After a missing one nothing is left of it */
        R.against = 0u;
    if (ce_near(canon, usual, 5u) && since >= usual / 2u + usual / 8u && since <= usual + usual / 2u)
        gap = H.period = usual;
    else if (!known)
        gap = H.period = next;
    else if (ce_near(since, canon, 3u))
        gap = H.period = canon;
    else {
        if (ce_near(since, usual, 3u))
            R.against = canon;
        if (against && against == R.against) {
            H.period = next = usual;
            gap = clock < usual ? clock : usual;
        } else {
            H.period = clock;
            if (clock < next) /* it may be short only because the picture before was late. No picture whose rate counts comes faster than PERIOD_RATED */
                next = clock > PERIOD_RATED ? clock : next < PERIOD_RATED ? next : PERIOD_RATED;
            gap = clock < next ? clock : next;
        }
    }
    H.fresh = gap + next - next / 16u;
}

/* ---- the words ---- */
/* Are Canon's 12 words built as we know them? */
CODE static uint32_t form_check(const int32_t *m)
{
    const uint32_t low = ((uint32_t)(m[CALM_EDGES_MATRIX_X_BY_X] | m[CALM_EDGES_MATRIX_X_BY_Y]) & 0x3FFu) |
                         ((uint32_t)(m[CALM_EDGES_MATRIX_BEND_X] | m[CALM_EDGES_MATRIX_BEND_Y]) & 0xFFu);
    return !low && (uint32_t)m[CALM_EDGES_MATRIX_ON] <= 1u && m[CALM_EDGES_MATRIX_ONE] == 0x100 &&
           m[CALM_EDGES_MATRIX_Y_BY_Y] == m[CALM_EDGES_MATRIX_X_BY_X] && !((int64_t)m[CALM_EDGES_MATRIX_Y_BY_X] + m[CALM_EDGES_MATRIX_X_BY_Y]);
}

/* What the body holds, where the lens stands, and the turning rate */
CODE static NOINLINE void end_read(uint32_t frame)
{
    const uint32_t shares = CE_READ(CANON_LENS_SHARES) != 0u, on = ce_sensors_on();
    const uint32_t lens = shares ? CE_READ(CANON_LENS_POSITION) : 0u; /* read once: both halves belong together */
    H.position = lens << 16 | lens >> 16;
    H.picture.position[CALM_EDGES_YAW] = (int32_t)H.position >> 16;
    H.picture.position[CALM_EDGES_PITCH] = low_of(H.position);
    H.picture.share[CALM_EDGES_YAW] = !shares ? 255u : on ? block(AT_SHARE_SIDE) >> 16 : 0u; /* as EIS_CalcHom reads them */
    H.picture.share[CALM_EDGES_PITCH] = !shares ? 255u : on ? block(AT_SHARE_UP) & 0xFFFFu : 0u;
    H.quality = 0u;
    H.rate[0] = H.rate[1] = 0;
    if (on)
        rate_read(frame);
}

/* Ours goes further than Canon only with the lens that was measured, and there only as long as Canon has its usual limit: it has a smaller one with movie
 * cropping. With every other lens Canon's own limit for this focal length counts: how far the corners may go depends on how the lens draws them, and nobody has
 * measured that. calm_edges_corner_load() knows the room, but not the lens */
CODE int32_t ce_limit_find(uint32_t lens, int32_t ours, int32_t canon)
{
    return canon < (lens != CALM_EDGES_LENS_OTHER ? LIMIT_CANON : ours) ? canon : ours;
}

/* Strength and limit belong to the focal length, which a zoom changes with every picture */
CODE static NOINLINE void strength_follow(uint32_t focal)
{
    if (H.focal != focal || H.lens != H.now.strength || !focal) {
        H.focal = focal;
        H.lens = H.now.strength;
        H.strength = calm_edges_strength_find(H.lens, focal);
        H.limit = calm_edges_limit_find(focal);
    }
    for (uint32_t a = 0u; a < 2u; ++a)
        H.picture.limit[a] = ce_limit_find(H.lens, H.limit, (int32_t)CE_READ(CANON_DIGITAL_IS_LIMITS + 4u * a));
}

/* 0: another picture. REC may change the movie mode; when the pictures then really come at another rate, that is another one too */
CODE static uint32_t mode_fits(void)
{
    const uint32_t fits = ce_mode_fits(&H.now, ce_mode());
    H.odd = fits != CE_FITS_PARTNER || ce_rate_fits(&H.now) ? 0u : H.odd + 1u;
    return fits != CE_FITS_NOT && H.odd <= ODD_MOST;
}

/* What needs Canon's words at once is asked before everything else: a reason that lets ours fade must not hide it */
CODE static uint32_t at_once_find(void)
{
    if (!mode_fits())
        return CE_WHY_OTHER_MODE;
    if (CE_READ(CANON_DIGITAL_IS) != CE_ENHANCED)
        return CE_WHY_NOT_ENHANCED;
    if (CE_AT_ONCE >> H.now.why & 1u)
        return H.now.why;
    return H.form ? CE_WHY_NONE : CE_WHY_WORDS;
}

/* The worker looks ten times a second only, so each picture compares the lens by itself */
CODE static uint32_t lens_find(void)
{
    if (ce_lens_number() != H.now.lens)
        return CE_WHY_OTHER_LENS;
    if (H.now.why && H.now.why != CE_WHY_SENSORS)
        return H.now.why;
    if (!ce_lens_there() || (H.now.focal && H.picture.focal != H.now.focal))
        return CE_WHY_OTHER_LENS;
    const uint32_t other = ce_lens_state() ^ H.now.state;
    if (other)
        return other & CE_LENS_SWITCH ? CE_WHY_SWITCH : other & CE_LENS_TOLD ? CE_WHY_LENS_BENDS : CE_WHY_LENS_STARTS;
    return H.now.why;
}

CODE static NOINLINE uint32_t why_find(const int32_t *matrix)
{
    uint32_t why = at_once_find();
    if (!why)
        why = lens_find();
    if (why)
        return why;
    const uint32_t alive = ce_shared.alive; /* read before the clock, or it could be the later one */
    if (ce_clock() - alive > HELD_UP_US)
        return CE_WHY_WORKER;
    if (!H.angled)
        return CE_WHY_NO_ANGLE;
    if (H.steps >> 16 >= CE_STEPS || (H.steps & 0xFFFFu) >= CE_STEPS)
        return CE_WHY_STEP;
    if (!matrix[CALM_EDGES_MATRIX_ON])
        return CE_WHY_THROUGH;
    if ((CE_READ(CANON_DIGITAL_IS_SIDE + AXIS_STATE) & 0xFu) != AXIS_RUNS || (CE_READ(CANON_DIGITAL_IS_UP + AXIS_STATE) & 0xFu) != AXIS_RUNS)
        return CE_WHY_CANON_FADES;
    if (!H.strength.own)
        return CE_WHY_RANGE;
    return H.now.rated && H.quality != GOOD ? CE_WHY_RATE : CE_WHY_NONE;
}

CODE static NOINLINE void picture_prepare(uint32_t frame, const int32_t *matrix)
{
    struct calm_edges_picture *p = &H.picture;
    const uint32_t good = H.now.rated && H.quality == GOOD;
    p->frame = frame;
    p->period = H.period;
    p->active = H.why == CE_WHY_NONE || H.why == CE_WHY_RATE; /* a single missing rate: the word runs on; from the second one on Canon's */
    p->aside = !H.own;
    p->strength.own = H.strength.own, p->strength.held = H.strength.held;
    p->rated = !H.now.rated ? CALM_EDGES_RATE_UNUSED : good ? CALM_EDGES_RATE_GOOD : CALM_EDGES_RATE_MISSING;
    p->rate[CALM_EDGES_YAW] = good ? H.rate[1] * 256 : 0;
    p->rate[CALM_EDGES_PITCH] = good ? H.rate[0] * 256 : 0;
    for (uint32_t a = 0u; a < 2u; ++a)
        p->output[a] = H.now.output[a], p->source[a] = H.now.source[a];
    p->matrix = matrix;
}

/* Canon's words are right in the picture already. When it was ours, or its way back, that is written */
CODE static NOINLINE void words_write(int32_t *matrix, uint32_t result)
{
    /* The calculation can refuse by itself. That is said from the first picture on, also while our last word still fades and in Canon's clips */
    if (!H.why && !H.calculation.runs)
        H.why = H.calculation.wait ? CE_WHY_BENT : CE_WHY_WAITED;
    if (result != CALM_EDGES_RESULT_OWN)
        return;
    if (!matrix[CALM_EDGES_MATRIX_ON] || !H.form)
        return;
    matrix[CALM_EDGES_MATRIX_BEND_X] = H.words.word[0];
    matrix[CALM_EDGES_MATRIX_BEND_Y] = H.words.word[1];
    H.used = 1u;
}

/* ---- the clip ---- */
#if CE_LOG
/* REC may have changed the movie mode since the worker looked. The log names the one of the clip, and the one of the standby as the one before it */
CODE static void first_mode_follow(uint32_t mode)
{
    struct ce_conditions *first = &ce_clip.first;
    if (mode == first->mode)
        return;
    first->before = first->mode;
    first->mode = mode;
}

/* The first picture of a recording. "told": the conditions are whole and hold for this call. Without them nobody has allowed a log, so there is none */
CODE static NOINLINE void clip_begin(uint32_t told)
{
    const uint32_t number = ce_clip.begun + 1u;
    ce_clip.begun = number;
    H.stops = ce_clip.stops;
    H.keeps = told && H.now.keep && ce_clip.state == CE_CLIP_FREE;
    if (!H.keeps) {
        if (ce_shared.chosen)
            ce_clip.missed = (ce_clip.missed & 0xFFFF0000u) + 0x10000u + (number & 0xFFFFu); /* both in one go; reader: calm_edges_log.c */
        return;
    }
    for (uint32_t i = 0u; i < sizeof H.now / 4u; ++i)
        ((volatile uint32_t *)&ce_clip.first)[i] = ((const volatile uint32_t *)&H.now)[i];
    for (uint32_t i = 0u; i < sizeof ce_sleep / 4u; ++i)
        ((volatile uint32_t *)&ce_clip.sleep)[i] = ((const volatile uint32_t *)&ce_sleep)[i];
    first_mode_follow(ce_mode());
    ce_clip.focal = CE_READ(CANON_LENS_FOCAL);
    ce_clip.limit[0] = CE_READ(CANON_DIGITAL_IS_LIMITS), ce_clip.limit[1] = CE_READ(CANON_DIGITAL_IS_LIMITS + 4u);
    ce_clip.count = ce_clip.lost = ce_clip.longest = ce_clip.slow = ce_clip.latest = 0u;
    ce_clip.number = number;
    ce_clip.began = ce_clip.last = H.begin;
    CE_BARRIER(); /* all of it before the state; reader: calm_edges_log.c */
    ce_clip.state = CE_CLIP_RUNS;
}
#endif

#if CE_LOG
/* Whose words a clip gets, and whether its pictures are kept, is settled with its first picture and stays until its end */
CODE static NOINLINE void clip_follow(uint32_t told)
{
    const uint32_t clip = CE_READ(CANON_RECORDING_STATE) == CE_RECORDS;
    const uint32_t begins = clip && (!H.clip || ce_clip.stops != H.stops);
    if (told && (begins || !H.clip))
        H.own = H.now.own;
    if (begins)
        clip_begin(told);
    H.clip = clip;
}
#else
/* Without the log each picture is for our words, also when Calm Edges is chosen for the first time while a clip runs */
CODE static void clip_follow(uint32_t told) { H.own = told ? H.now.own : H.own; }
#endif

#if CE_LOG
CODE static uint32_t half(int32_t number) { return (uint32_t)calm_edges_number_limit(number, 0x7FFF); }
CODE static uint32_t two_of(const int32_t *word) { return pair((int32_t)half(word[0]), (int32_t)half(word[1])); }

/* The row stands there before its number counts */
CODE static NOINLINE void picture_keep(uint32_t frame)
{
    if (!H.clip || !H.keeps || ce_clip.state != CE_CLIP_RUNS)
        return;
    const uint32_t at = ce_clip.count;
    ce_clip.last = H.begin;
    if (!at || frame != ce_clip.frame) { /* Canon may ask twice for the same picture */
        ce_clip.frame = frame;
        ce_clip.frame_at = H.begin;
    }
    if (at >= CE_PICTURES) {
        ++ce_clip.lost;
        return;
    }
    struct ce_row *to = &ce_clip.row[at];
    to->frame = frame, to->time = H.time;
    to->rate[0] = H.rate[0], to->rate[1] = H.rate[1];
    to->angle = H.angled ? H.waiting[frame & (WAITING - 1u)].angle : 0u;
    to->lens = H.position;
    to->canon = to->ours = H.canon;
    if (H.used)
        to->ours = two_of(H.words.word);
    else if (H.calculation.runs)
        to->ours = pair((int32_t)half(H.calculation.track[0].want), (int32_t)half(H.calculation.track[1].want));
    to->focal = (uint16_t)H.picture.focal;
    to->strength = (uint16_t)calm_edges_strength_now_read(&H.calculation);
    to->model = (uint16_t)(ce_lens_number() >> 16);
    to->share[0] = (uint8_t)H.picture.share[CALM_EDGES_PITCH], to->share[1] = (uint8_t)H.picture.share[CALM_EDGES_YAW];
    to->quality = (uint8_t)H.quality;
    to->why = (uint8_t)H.why;
    to->flags = (uint8_t)((H.used ? CE_USED : 0u) | (H.own ? CE_CHOSEN : 0u) | (H.angled ? CE_ANGLED : 0u) | (CE_READ(CANON_LENS_SHARES) ? CE_SHARES : 0u));
    to->spare = 0u;
    CE_BARRIER();
    ce_clip.count = at + 1u;
}

/* For every picture, also those without a log or without room in it: the time from the begin to the end of our call */
CODE static NOINLINE void time_note(void)
{
    const uint32_t took = ce_clock() - H.begin;
    if (took > ce_clip.longest_ever)
        ce_clip.longest_ever = took;
    if (!H.clip || !H.keeps || ce_clip.state != CE_CLIP_RUNS)
        return;
    ce_clip.longest = took > ce_clip.longest ? took : ce_clip.longest;
    ce_clip.slow += took > CE_SLOW_US;
    const uint32_t after = H.angled ? H.begin + took - H.time : 0u;
    ce_clip.latest = after > ce_clip.latest ? after : ce_clip.latest;
}
#endif

/* All that is read for a picture, and what speaks against our words in it */
CODE static NOINLINE void picture_look(uint32_t frame, const int32_t *matrix)
{
    H.used = 0u;
    angle_find(frame);
    H.form = form_check(matrix);
    H.picture.focal = CE_READ(CANON_LENS_FOCAL);
    period_find(frame);
    end_read(frame);
    strength_follow(H.picture.focal);
    H.why = why_find(matrix);
#if CE_LOG
    H.canon = two_of(&matrix[CALM_EDGES_MATRIX_BEND_X]);
#endif
}

CODE static NOINLINE void picture_do(uint32_t frame, int32_t *matrix)
{
    const uint32_t told = conditions_copy() && stack_enough();
    clip_follow(told); /* also without permission, or a log would begin in the middle of a clip */
    if (!told)
        return;
    picture_look(frame, matrix);
    if (CE_AT_ONCE >> H.why & 1u)
        calm_edges_state_clear(&H.calculation); /* else the next clip would begin with the last word of this one */
    else {
        picture_prepare(frame, matrix);
        words_write(matrix, calm_edges_picture_calculate(&H.calculation, &H.picture, &H.words));
    }
#if CE_LOG
    picture_keep(frame);
#endif
}

/* Hook at SetHom: the 12 words for this picture are ready, and Canon stores them right after us */
CODE void calm_edges_words_receive(uint32_t frame, int32_t *matrix)
{
    if (ce_shared.rests) {
        if (!H.empty)
            calm_edges_state_clear(&H.calculation); /* once: when it is chosen again, nothing of before is left */
        H.empty = 1u;
        return;
    }
    H.empty = 0u;
    H.begin = ce_clock();
    depth_note();
    ce_shared.place = H.place;
#if CE_LOG
    ce_clip.busy = 1u;
    CE_BARRIER(); /* the worker sees this before we look at its state of the clip, or we see that it has ended the clip */
#endif
    picture_do(frame, matrix);
#if CE_LOG
    time_note();
    CE_BARRIER();
    ce_clip.busy = 0u;
#endif
}
