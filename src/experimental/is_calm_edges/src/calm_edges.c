/* SPDX-License-Identifier: GPL-2.0-or-later */
/* calm_edges: see calm_edges.h. The way of one picture: turn since the picture before -> own angle (calm_edges_angle.c) -> word with a soft limit that also keeps
 * the corners inside (calm_edges_limit.c) -> from Canon's word to ours, or back, without a jump.
 * Little stack: it runs in a task of Canon with 1 KB. So the steps are functions of their own that end before the next one begins (noinline), and what lies between
 * them stands in the state. The longest way needs 180 bytes by the compiler. */
#include "calm_edges.h"
#include "calm_edges_part.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

#define LEAK_GAP 500u                           /* 1/1000 Hz, change from one source to the other: gone after about a second */
#define GAP_LEAST 32                            /* 1/8 count: too small to see */
#define SAME_MOST 1000000u                      /* us: a gyro always shows some noise. Exactly the same for longer: the controller does not run */
#define WAIT_LEAST 5000000u                     /* us with Canon's words after a wrong input */
#define WAIT_WILD 1000000u                      /* us, at least so long after the last picture with a rate that no hand makes */
#define WAIT_MOST 30000000u                     /* when it was wrong again and again */
#define STEP_MOST 256u                          /* largest step of the own word in one picture, 0.8 degree, in 1/65536 of .factor */
#define REPEATED_MOST 8u                        /* the same number of a picture so often: it stands still */
#define AGE_RATED 4000000u                      /* us, a state that is not new any more: Canon's zero point is off the rate already, so no turn at the begin may count as one */
#define ZERO_MOST_RATE 292817                   /* 1 degree/s: what may be left of the zero point then, Canon itself allows 0.5. Without this limit a long pan is learned as zero */
#define ZERO_MOST_ANGLE 0x20000000              /* no limit: the sum behind Canon's low cut is not known at the begin, and only learning takes its error away */
#define PERIOD_USUAL 33333u                     /* us, when the period makes no sense */
#define PERIOD_LEAST 4000u
#define PERIOD_MOST 100000u
#define FOCAL_MOST 2000u                        /* mm */
#define FOCAL_LEAST 14u                         /* below and above these no strength is safe for a lens that was not measured: shorter ones need more than LIMIT_PROVEN */
#define FOCAL_WHOLE 28u                         /* up to here the whole calculated strength, */
#define FOCAL_LAST 50u                          /* and 0.5 here */
#define FOCAL_MEASURED 35u
#define LIMIT_MEASURED 44                       /* counts at 35 mm */
#define LIMIT_ANGLE 1540u                       /* 44 * 35 */
#define LIMIT_PROVEN 85                         /* counts: Canon itself never goes further with any lens, so nobody has seen that the picture unit takes more */
#define OWN_CALCULATED 205                      /* 0.8 */
#define LEAK_SCALE 600u                         /* 1/1000 Hz: a new focal length counts wholly after about half a second */
#define SCALE_MOST 0x40000000
#define FOCAL_SCALE 227u                        /* points for each mm, Canon's number */
#define POINTS_MOST 8192u
#define ANGLE_MOST 32767                        /* Canon keeps its angle in 16 bits */
#define WORD_INSIDE 0x20000000
#define LOAD_ALL (CALM_EDGES_ONE * CALM_EDGES_ONE)      /* a corner that has no room at all, whatever the words are */
#define LEAK_MOST 4096u                         /* far above Canon's largest one */
enum { SINGLE_NONE, SINGLE_NOW, SINGLE_BEFORE };        /* values of .single */

CODE void calm_edges_state_clear(struct calm_edges *state)
{
    for (uint32_t i = 0u; i < sizeof *state / 4u; i++)
        ((volatile uint32_t *)state)[i] = 0u;   /* the image has no memset */
}

CODE struct calm_edges_strength calm_edges_strength_find(uint32_t lens, uint32_t focal)
{
    struct calm_edges_strength strength = {OWN_CALCULATED, 0};         /* the part that lens and sensor hold is not taken */
    if (lens == CALM_EDGES_LENS_RF35_F18)
        strength.own = 179;                     /* 0.7, measured */
    else if (focal < FOCAL_LEAST || focal > FOCAL_LAST)
        strength.own = 0;
    else if (focal > FOCAL_WHOLE)
        strength.own = (int16_t)(OWN_CALCULATED - (int32_t)((focal - FOCAL_WHOLE) * 7u >> 1));       /* 0.7 at 35 mm, as measured; 0.5 at 50 mm */
    return strength;
}

CODE int32_t calm_edges_limit_find(uint32_t focal)
{
    if (focal >= FOCAL_MEASURED)
        return LIMIT_MEASURED;
    int32_t limit = (int32_t)calm_edges_divide(LIMIT_ANGLE, focal ? focal : 1u);
    return limit < LIMIT_PROVEN ? limit : LIMIT_PROVEN;
}

CODE void calm_edges_angle_keep(struct calm_edges *state, const struct calm_edges_angle *angle)
{
    struct calm_edges_angle *to = &state->angle[angle->frame & (CALM_EDGES_KEPT - 1u)];
    for (uint32_t i = 0u; i < sizeof *to / 4u; i++)
        ((volatile uint32_t *)to)[i] = ((const volatile uint32_t *)angle)[i];       /* and no memcpy */
}

/* the kept angle of this picture, or 0 when there is none that can be right */
CODE static const struct calm_edges_angle *calm_edges_angle_find(const struct calm_edges *state, uint32_t frame)
{
    const struct calm_edges_angle *angle = &state->angle[frame & (CALM_EDGES_KEPT - 1u)];
    if (angle->frame != frame || !angle->known)
        return 0;
    for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++)
        if (calm_edges_number_limit(angle->angle[a], ANGLE_MOST) != angle->angle[a] || angle->leak[a] > LEAK_MOST)
            return 0;
    return angle;
}

/* sizes that can be right: without them nobody knows where the corners are */
CODE static uint32_t calm_edges_sizes_check(const struct calm_edges_picture *picture)
{
    for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++) {
        int32_t center = picture->matrix[CALM_EDGES_MATRIX_CENTER_X + a];
        if (!picture->output[a] || picture->output[a] > picture->source[a] || picture->source[a] > POINTS_MOST ||
            calm_edges_number_limit(center, (int32_t)POINTS_MOST) != center)
            return 0u;
    }
    return 1u;
}

/* Limits and sizes: without both nobody knows how far a picture may be bent, so nothing of ours may stand in it, not even the rest of a fade */
CODE static uint32_t calm_edges_room_check(const struct calm_edges_picture *picture)
{
    return picture->limit[0] > 0 && picture->limit[1] > 0 && calm_edges_sizes_check(picture);
}

/* the switch, a lens that has a strength, limits and sizes */
CODE static uint32_t calm_edges_picture_check(const struct calm_edges_picture *picture)
{
    if (!picture->active || !picture->strength.own || !picture->matrix[CALM_EDGES_MATRIX_ON])
        return 0u;
    return picture->focal && picture->focal <= FOCAL_MOST && calm_edges_room_check(picture);
}

/* A rate that is there when it is wanted (step E1). One picture without it goes on with the last rate, when there were own words for the picture before it: changing to
 * Canon's word and back would shake the edges more than the small error, which the next rate puts right. Two in a row are a fault: Canon's words */
CODE static uint32_t calm_edges_rate_check(const struct calm_edges *state, const struct calm_edges_picture *picture, uint32_t known)
{
    return picture->rated != CALM_EDGES_RATE_MISSING || (known && state->rated && state->runs && state->single != SINGLE_NOW);
}

/* Forgets the own angle, not the last angle of Canon. */
CODE static void calm_edges_own_clear(struct calm_edges *state)
{
    state->load = 0u;
    state->single = SINGLE_NONE;
    for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++) {
        struct calm_edges_track *track = &state->track[a];
        track->own = track->pan = track->sum = track->rest = track->steady = track->mean = 0;
        track->age = state->rated ? AGE_RATED : 0u;
        track->bent = track->swung = 0u;
    }
}

/* Time between two pictures in us */
CODE static uint32_t calm_edges_period_find(const struct calm_edges_picture *picture)
{
    return picture->period >= PERIOD_LEAST && picture->period <= PERIOD_MOST ? picture->period : PERIOD_USUAL;
}

/* Time since the picture before in us, and the sum since the last one with an angle. After a jump of the number nobody knows how far the camera has turned: the angle begins anew. */
CODE static uint32_t calm_edges_time_add(struct calm_edges *state, const struct calm_edges_picture *picture)
{
    uint32_t pictures = picture->frame - state->frame;
    uint32_t period = calm_edges_period_find(picture);
    if (!state->started || pictures > CALM_EDGES_SINCE_MOST / PERIOD_LEAST || pictures * period > CALM_EDGES_SINCE_MOST) {
        state->primed = 0u;
        calm_edges_own_clear(state);
        pictures = 1u;
    }
    pictures = pictures ? pictures : 1u;        /* the same number for ever: time goes on all the same */
    state->started = 1u;
    state->frame = picture->frame;
    state->since += pictures * period;
    return pictures * period;
}

/* Strength and limit for this focal length (steps E5, E6, E7).
 * Focal length, strength and limit as they count now. A new state takes them at once, later they follow softly */
CODE static __attribute__((noinline)) void calm_edges_scale_follow(struct calm_edges *state, const struct calm_edges_picture *picture, uint32_t since)
{
    if (state->focal != picture->focal) {
        state->focal = picture->focal;
        state->factor = calm_edges_divide(0xFFFFFFFFu, FOCAL_SCALE * picture->focal);        /* word = angle in 1/256 * 64 / (227 mm) */
    }
    uint32_t rest = state->scaled ? calm_edges_leak_find(LEAK_SCALE, since) : 0u;
    state->scaled = 1u;
    for (uint32_t i = 0u; i < CALM_EDGES_SCALES; i++) {
        int64_t part = (int64_t)state->factor * (i == CALM_EDGES_SCALE_OWN ? picture->strength.own : picture->strength.held) / 256;
        int32_t want = i < CALM_EDGES_SCALE_LIMIT ? calm_edges_number_limit(part, SCALE_MOST)
                                                  : calm_edges_number_limit(picture->limit[i - CALM_EDGES_SCALE_LIMIT], CALM_EDGES_LIMIT_MOST) * 256;
        state->scale[i] = want + calm_edges_number_scale((int64_t)state->scale[i] - want, rest, 16u);
    }
}

/* Is the turning rate one that no hand makes? Only a good one says anything. While it is, there is no new try, and for a moment after it neither. @return 1: it begins now */
CODE static uint32_t calm_edges_wild_check(struct calm_edges *state, const struct calm_edges_picture *picture, uint32_t a)
{
    struct calm_edges_track *track = &state->track[a];
    if (picture->rated == CALM_EDGES_RATE_UNUSED)
        track->wild = 0u;
    else if (picture->rated == CALM_EDGES_RATE_GOOD)
        calm_edges_wild_add(track, picture->rate[a], calm_edges_period_find(picture));
    if (track->wild <= CALM_EDGES_WILD_LONG)
        return 0u;
    uint32_t begins = !state->wait;
    state->wait = state->wait > WAIT_WILD ? state->wait : WAIT_WILD;
    return begins;
}

/* Does an axis stand still? Then Canon's words until it moves. Is its rate or its result one that no movement can make? Then for a while, longer when it happens again
 * and again. @return 0: the angle counts */
CODE static __attribute__((noinline)) uint32_t calm_edges_wait_find(struct calm_edges *state, const struct calm_edges_picture *picture, const struct calm_edges_angle *angle, uint32_t since)
{
    uint32_t still = 0u, rated = state->rated;
    state->wait -= state->wait < since ? state->wait : since;
    for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++) {
        struct calm_edges_track *track = &state->track[a];
        if (angle->angle[a] != track->last && (!rated || (picture->rated == CALM_EDGES_RATE_GOOD && picture->rate[a] != track->rate)))
            track->same = 0u;
        else if (track->same <= SAME_MOST)
            track->same += since;
        still |= track->same > SAME_MOST;
        if (calm_edges_wild_check(state, picture, a) || track->bent > CALM_EDGES_BEND_LONG || track->swung > CALM_EDGES_SWING_LONG) {
            state->doubt = 2u * state->doubt + WAIT_LEAST;
            state->wait = state->doubt = state->doubt < WAIT_MOST ? state->doubt : WAIT_MOST;
            track->bent = track->swung = 0u;
        }
    }
    if (!state->wait)
        state->doubt -= state->doubt < since / 2u ? state->doubt : since / 2u;
    return state->wait | still;
}

/* Is there an angle for this picture, and one before it? A short hole keeps the own angle; after a long one it begins at 0 again.
 * @return the time between the two; 0: the turn is not known */
CODE static __attribute__((noinline)) uint32_t calm_edges_angle_check(struct calm_edges *state, const struct calm_edges_picture *picture)
{
    const struct calm_edges_angle *angle = calm_edges_angle_find(state, picture->frame);
    uint32_t since = state->since, known = state->primed;
    if (since > CALM_EDGES_SINCE_MOST) {
        since = state->since = CALM_EDGES_SINCE_MOST;
        known = 0u;
        calm_edges_own_clear(state);
    }
    if (!angle || state->repeated > REPEATED_MOST || !calm_edges_picture_check(picture) || !calm_edges_rate_check(state, picture, known)) {
        state->primed = known;
        return 0u;
    }
    if (state->rated != (picture->rated != CALM_EDGES_RATE_UNUSED)) {     /* the other source: what was added up does not belong to it */
        state->rated ^= 1u;
        known = 0u;
        calm_edges_own_clear(state);
    }
    state->primed = 1u;
    state->since = 0u;
    if (calm_edges_wait_find(state, picture, angle, since)) {
        calm_edges_own_clear(state);
        known = 0u;
    }
    if (!known) {                               /* the next picture can begin with this angle */
        state->scaled = 0u;
        for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++) {
            state->track[a].last = angle->angle[a];
            state->track[a].leak = angle->leak[a];
            state->track[a].rate = picture->rate[a];
        }
        return 0u;
    }
    state->single = picture->rated == CALM_EDGES_RATE_MISSING ? SINGLE_NOW : state->single == SINGLE_NOW ? SINGLE_BEFORE : SINGLE_NONE;
    return since;
}

/* The held angle (step E6).
 * what lens and sensor hold: the body its share of Canon's angle, the lens the rest */
CODE static int32_t calm_edges_held_find(const struct calm_edges_picture *picture, uint32_t axis, int32_t angle)
{
    uint32_t share = picture->share[axis] < 255u ? picture->share[axis] : 255u;
    return calm_edges_number_limit((int64_t)calm_edges_number_scale(angle, share * 257u, 16u) + picture->position[axis], 2 * ANGLE_MOST);  /* 257/65536 = 1/255 */
}

/* From the angles to the word (steps E5, E6).
 * own * own angle + held * held angle, as word with Canon's sign */
CODE static int32_t calm_edges_word_find(const struct calm_edges *state, const struct calm_edges_picture *picture, uint32_t axis)
{
    const struct calm_edges_track *track = &state->track[axis];
    int64_t held = (int64_t)calm_edges_held_find(picture, axis, track->last) * 256 * state->scale[CALM_EDGES_SCALE_HELD];
    int32_t word = calm_edges_number_limit(((int64_t)track->own * state->scale[CALM_EDGES_SCALE_OWN] + held) / 0x4000000, WORD_INSIDE);
    return axis == CALM_EDGES_PITCH ? -word : word;
}

/* limit of an axis as word */
CODE static int32_t calm_edges_most_find(const struct calm_edges *state, uint32_t axis)
{
    return state->scale[CALM_EDGES_SCALE_LIMIT + axis];
}

/* Soft limit, its leak (step E7).
 * How much faster the own angle leaks because the word of the picture before was near its limit, or a corner near the edge; in 1/1000 Hz */
CODE static __attribute__((noinline)) uint32_t calm_edges_fast_find(const struct calm_edges *state, const struct calm_edges_picture *picture, uint32_t axis)
{
    uint32_t corner = calm_edges_limit_leak((int32_t)state->load, CALM_EDGES_ONE);
    uint32_t leak = calm_edges_limit_leak(calm_edges_word_find(state, picture, axis), calm_edges_most_find(state, axis));
    return leak > corner ? leak : corner;
}

/* Soft limit (step E7).
 * the own word of this picture, into track.want */
CODE static __attribute__((noinline)) void calm_edges_want_find(struct calm_edges *state, const struct calm_edges_picture *picture, uint32_t axis)
{
    state->track[axis].want = calm_edges_limit_soften(calm_edges_word_find(state, picture, axis), calm_edges_most_find(state, axis));
}

/* Room of the corners (step E8).
 * Makes both words smaller by the same part when a corner comes near the edge of the source, so that it stops softly before it. */
CODE static __attribute__((noinline)) void calm_edges_corner_fit(struct calm_edges *state)
{
    if (state->load <= CALM_EDGES_ONE * 3 / 4)
        return;
    uint32_t part = calm_edges_divide((uint32_t)calm_edges_limit_soften((int32_t)state->load, CALM_EDGES_ONE) << 16, state->load + 1u);
    for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++)
        state->track[a].want = calm_edges_number_scale(state->track[a].want, part, 16u);
}

/* Largest step (step E9).
 * A step of the own word that no hand can make comes from one wrong value: only a part of it goes out, the rest joins the gap and fades. */
CODE static void calm_edges_step_limit(struct calm_edges_track *track, int32_t last, int32_t most)
{
    track->out = last + calm_edges_number_limit((int64_t)track->out - last, most);
    track->gap = track->out - track->want;
}

/* Fade between Canon's word and ours (step E10).
 * The word that goes out: the source that is followed and the gap to the one before, which fades. With a new source the gap is chosen so that the word goes on
 * as with the old one. @param rest what is left of a gap after this picture, in 1/65536 */
CODE static __attribute__((noinline)) void calm_edges_tracks_join(struct calm_edges *state, const struct calm_edges_picture *picture, uint32_t before, uint32_t rest)
{
    uint32_t base = state->base;
    for (struct calm_edges_track *track = state->track; track < &state->track[CALM_EDGES_AXES]; track++) {
        int32_t canon = calm_edges_number_limit(picture->matrix[CALM_EDGES_MATRIX_BEND_X + (track - state->track)], CALM_EDGES_LIMIT_MOST * 256);
        track->gap = calm_edges_number_scale(track->gap, rest, 16u);
        if (base && !before)
            track->gap += canon - track->want;
        else if (!base && before)
            track->gap = track->out - track->canon;
        if (track->gap < GAP_LEAST && track->gap > -GAP_LEAST)
            track->gap = 0;
        int32_t last = track->out;
        track->out = (base ? track->want : canon) + track->gap;
        if (base)
            calm_edges_step_limit(track, last, calm_edges_number_scale(state->factor, STEP_MOST, 16u));
        track->canon = canon;
    }
}

/* Largest word (steps E7, E10).
 * No word goes further than the limit of now, also when the one that the calculation follows is still larger, because it changes softly or stands still during a
 * refusal. Canon's own word is always allowed. */
CODE static void calm_edges_out_limit(struct calm_edges *state, const struct calm_edges_picture *picture, uint32_t axis)
{
    struct calm_edges_track *track = &state->track[axis];
    int32_t most = calm_edges_most_find(state, axis), now = calm_edges_number_limit(picture->limit[axis], CALM_EDGES_LIMIT_MOST) * 256;
    int32_t canon = track->canon < 0 ? -track->canon : track->canon;
    most = now < most ? now : most;
    track->out = calm_edges_number_limit(track->out, most > canon ? most : canon);
}

/* Fade, limit (step E10).
 * The words that go out stop at the limit: ours, and a source with the gap that fades beside it.
 * @return 1: there is a gap, and the corners have to be looked at too. Our words alone have been fitted already, and Canon's are Canon's */
CODE static __attribute__((noinline)) uint32_t calm_edges_gap_limit(struct calm_edges *state, const struct calm_edges_picture *picture)
{
    for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++)
        calm_edges_out_limit(state, picture, a);
    return state->track[0].gap || state->track[1].gap;
}

/* load of the corners with words that nobody has checked yet; all there is, when the sizes cannot be right */
CODE static __attribute__((noinline)) uint32_t calm_edges_load_find(const struct calm_edges_picture *picture, int32_t bend_x, int32_t bend_y)
{
    return calm_edges_sizes_check(picture) ? calm_edges_corner_load(picture, bend_x, bend_y) : LOAD_ALL;
}

/* Fade, corners (step E10).
 * ... or where a corner of the picture reaches the edge of the source. On the way to our words both get smaller. On the way back to Canon's words only what is ours
 * in them gets smaller: Canon's own word stays whole, also when it alone needs more than we allow ourselves. The load grows at least as fast as the words, so the
 * part found on a straight line is never too large. */
CODE static __attribute__((noinline)) void calm_edges_gap_fit(struct calm_edges *state, const struct calm_edges_picture *picture)
{
    struct calm_edges_track *track = state->track;
    uint32_t load = calm_edges_load_find(picture, track[0].out, track[1].out), part = 0u;
    if (load <= CALM_EDGES_ONE)
        return;
    if (state->base)
        part = calm_edges_divide(CALM_EDGES_ONE << 16, load + 1u);
    else if (load < LOAD_ALL) {
        uint32_t canon = calm_edges_load_find(picture, track[0].canon, track[1].canon);
        part = canon < CALM_EDGES_ONE ? calm_edges_divide((CALM_EDGES_ONE - canon) << 16, load - canon + 1u) : 0u;
    }
    for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++) {
        int32_t from = state->base ? 0 : track[a].canon;
        track[a].out = from + calm_edges_number_scale((int64_t)track[a].out - from, part, 16u);
    }
}

/* The same picture once more. Its movement counts only once, but its 12 words can be others now: a new shift or roll moves the corners. So the word that went out goes
 * along with Canon's as far as that one stands in it, and is held against the limit; the caller looks at the corners after that (step E10).
 * When something speaks against our words by now, the way back to Canon's begins here, and the strength of the calculation before counts no more. */
CODE static __attribute__((noinline)) void calm_edges_picture_repeat(struct calm_edges *state, const struct calm_edges_picture *picture)
{
    uint32_t refused = !calm_edges_picture_check(picture), leaves = state->base && refused;
    if (refused)
        state->base = state->runs = 0u;
    for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++) {
        struct calm_edges_track *track = &state->track[a];
        int32_t canon = calm_edges_number_limit(picture->matrix[CALM_EDGES_MATRIX_BEND_X + a], CALM_EDGES_LIMIT_MOST * 256);
        if (leaves)
            track->gap = track->out - track->canon;
        if (!state->base)
            track->out += canon - track->canon;
        track->canon = canon;
        calm_edges_out_limit(state, picture, a);
    }
}

/* Canon's words at once, for a picture whose limits or sizes cannot be right. Ours come back softly after it */
CODE static __attribute__((noinline)) void calm_edges_words_drop(struct calm_edges *state, const struct calm_edges_picture *picture)
{
    state->base = state->runs = 0u;
    for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++) {
        struct calm_edges_track *track = &state->track[a];
        track->out = track->canon = calm_edges_number_limit(picture->matrix[CALM_EDGES_MATRIX_BEND_X + a], CALM_EDGES_LIMIT_MOST * 256);
        track->gap = 0;
    }
}

/* One picture further: turn, own words, corners, and what goes out. Each step ends before the next begins, so their stacks do not add up. */
CODE static void calm_edges_picture_make(struct calm_edges *state, const struct calm_edges_picture *picture)
{
    struct calm_edges_track *track = state->track;
    uint32_t before = state->base, since = calm_edges_time_add(state, picture), turned = calm_edges_angle_check(state, picture);
    state->runs = turned > 0u;
    state->base = state->runs && !picture->aside;
    if (turned) {
        calm_edges_scale_follow(state, picture, turned);
        const struct calm_edges_angle *angle = &state->angle[picture->frame & (CALM_EDGES_KEPT - 1u)];
        for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++) {
            if (state->rated)
                calm_edges_turn_make(&track[a], state->single == SINGLE_NOW ? track[a].rate : picture->rate[a], angle->angle[a], angle->leak[a], turned,
                                     calm_edges_period_find(picture), state->single == SINGLE_BEFORE);
            else {
                calm_edges_turn_find(&track[a], angle->angle[a], angle->leak[a], turned);
                calm_edges_low_cut_remove(&track[a], turned);
            }
            calm_edges_own_add(&track[a], calm_edges_fast_find(state, picture, a), turned, state->rated ? ZERO_MOST_RATE : ZERO_MOST_ANGLE);
            calm_edges_want_find(state, picture, a);
        }
        state->load = calm_edges_corner_load(picture, track[0].want, track[1].want);
        calm_edges_corner_fit(state);
    }
    calm_edges_tracks_join(state, picture, before, calm_edges_leak_find(LEAK_GAP, since));
    if (calm_edges_gap_limit(state, picture))
        calm_edges_gap_fit(state, picture);
}

CODE uint32_t calm_edges_strength_now_read(const struct calm_edges *state)
{
    if (!state->runs)
        return 0u;                              /* word = angle * own * 64 / (227 mm): the way of calm_edges_scale_follow() back */
    return (uint32_t)((state->scale[CALM_EDGES_SCALE_OWN] * (int64_t)(FOCAL_SCALE * state->focal) + 0x800000) >> 24);
}

CODE uint32_t calm_edges_picture_calculate(struct calm_edges *state, const struct calm_edges_picture *picture, struct calm_edges_words *words)
{
    uint32_t again = state->started && picture->frame == state->frame;
    state->repeated = !again ? 0u : state->repeated <= REPEATED_MOST ? state->repeated + 1u : state->repeated;
    if (!again || state->repeated > REPEATED_MOST)
        calm_edges_picture_make(state, picture);
    else if (state->base || state->track[0].gap || state->track[1].gap) {
        calm_edges_picture_repeat(state, picture);
        calm_edges_gap_fit(state, picture);
    }
    if (!calm_edges_room_check(picture))
        calm_edges_words_drop(state, picture);
    uint32_t own = state->base || state->track[0].gap || state->track[1].gap;
    for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++)
        words->word[a] = own ? state->track[a].out : picture->matrix[CALM_EDGES_MATRIX_BEND_X + a];
    return own ? CALM_EDGES_RESULT_OWN : CALM_EDGES_RESULT_CANON;
}
