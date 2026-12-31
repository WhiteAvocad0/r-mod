/* SPDX-License-Identifier: GPL-2.0-or-later */
/* calm_edges: the own angle of one axis, see calm_edges_part.h.
 * The turn of the camera comes ready made out of Canon's mean turning rate, or, as long as nobody has shown that this rate is good, out of Canon's angle.
 * Canon's controller makes its angle so: turn of the gyro -> low cut of 0.097 Hz -> sum that leaks, faster when the stabilizer has used much of its travel and
 * very fast during a pan. Here both are taken out, and the turn is added up again with a small leak that is always the same. The low cut must go too:
 * after a pan it answers with a long turn to the other side, which was never there and would bend the picture up to the limit. */
#include "calm_edges_part.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

/* Leaks and mean values as frequency in 1/1000 Hz. Tried on five clips of the RF 35mm F1.8 at 30 pictures a second; none of them is critical. */
#define LEAK_REST 80u                           /* the own angle goes back to 0 with this one: slow enough for every shake of a hand */
#define MEAN_PAN 300u
#define MEAN_REST 40u                           /* for what is left when the camera is at rest: an error of the sum below */
#define REST_STEP 292817                        /* 1 degree/s: a faster turn is a movement and must not count as such an error, */
#define REST_LEAST 29282                        /* or only so much, 0.1 degree/s */
#define AGE_YOUNG 4000000u                      /* us: at the start the sum is not known */
#define STEADY_MOST 10000000                    /* us: a turn to one side for so long is no pan any more */
#define LOW_CUT 97u                             /* Canon's, step 9 */
#define PAN_SPEED 1464085                       /* 5 degree/s: from here on a turn is wanted, from 10 on wholly */
#define PAN_FACTOR 11734u                       /* 256 / PAN_SPEED in 1/2^26 */
#define SPEED_MOST 0x8000000                    /* 458 degree/s */
#define ANGLE_MOST 0x20000000                   /* 32 rad: never reached, keeps a wrong input within 32 bits */
#define LEAK_MEAN 100u                          /* slow mean of the own angle: how bent the picture is held */
#define BEND_FREE 107000                        /* 0.37 degree: held bent by more than this, the turn counts as a pan more and more, wholly 1 degree later */
#define BEND_FACTOR 58671u                      /* 256 / 1 degree in 1/2^26 */
#define BEND_MOST 900000                        /* 3.1 degree: no movement of a camera holds the mean there, the input is wrong. Real jerks reach 1.6 */
#define FAST_LIMIT 250u                         /* leak of a word that lies well beyond its limit */
#define SUM_MOST 0x4000000                      /* 229 degree: more than any pan leaves in the sum */
#define WILD_SPEED 58563400                     /* 200 degree/s. The quickest hand in all recordings: 147, and over 120 for five pictures */
#define WILD_SWING 21961275                     /* 75 degree/s: to one side, and in the next picture to the other. Recorded: at most from 33 to 33 */
#define PER_MICROSECOND 4295u                   /* 2^32 / 10^6 */
#define X_FACTOR 27633u                         /* 2 pi * 65536 / 10^9 in 1/2^26 */
#define X_SMALL 0x2000u                         /* 1/8: up to here x / (1 - e^-x) is 1 + x / 2 */

/* The image is linked without the division of the compiler */
CODE uint32_t calm_edges_divide(uint32_t a, uint32_t b)
{
    uint32_t quotient = 0u, rest = 0u;
    for (uint32_t i = 32u; i--;) {
        uint32_t top = rest >> 31;
        rest = rest << 1 | (a >> i & 1u);
        if (top || rest >= b) {
            rest -= b;
            quotient |= 1u << i;
        }
    }
    return quotient;
}

CODE int32_t calm_edges_number_scale(int64_t number, uint32_t factor, uint32_t shift)
{
    uint64_t size = (number < 0 ? 0u - (uint64_t)number : (uint64_t)number) * factor >> shift;
    return number < 0 ? -(int32_t)size : (int32_t)size;
}

CODE int32_t calm_edges_number_limit(int64_t number, int32_t most)
{
    if (number > most)
        return most;
    return number < -most ? -most : (int32_t)number;
}

/* e^-x = (1 / e^(x/8))^8; the row for e^(x/8) ends after its fourth part */
CODE uint32_t calm_edges_rest_find(uint32_t x)
{
    uint32_t y = (x < 0x80000u ? x : 0x80000u) >> 3;
    uint32_t square = (uint32_t)((uint64_t)y * y >> 16);
    uint32_t rest = calm_edges_divide(0xFFFFFFFFu, 0x10000u + y + (square >> 1) + (uint32_t)((uint64_t)square * y * 10923u >> 32));     /* 10923/65536 = 1/6 */
    for (uint32_t i = 0u; i < 3u; i++)
        rest = (uint32_t)((uint64_t)rest * rest >> 16);
    return rest;
}

CODE uint32_t calm_edges_leak_find(uint32_t leak, uint32_t since)
{
    return calm_edges_rest_find((uint32_t)((uint64_t)leak * since * X_FACTOR >> 26));
}

/* angle = angle before * rest + turn * (1 - rest) / x: also a part of the turn itself has leaked. The leak changes from picture to picture, the mean of both counts. */
CODE void calm_edges_turn_find(struct calm_edges_track *track, int32_t angle, uint32_t leak, uint32_t since)
{
    uint32_t x = (uint32_t)((uint64_t)(leak + track->leak) * since * 131u >> 16);          /* 4000 / 10^6 / 2 = 131/65536 */
    x = x < 0x80000u ? x : 0x80000u;
    uint32_t rest = calm_edges_rest_find(x);
    uint32_t within = x < X_SMALL ? 4096u + (x >> 5) : calm_edges_divide(x << 12, 0x10000u - rest);
    int32_t turn = angle * 256 - calm_edges_number_scale(track->last, rest, 8u);
    track->turn = calm_edges_number_limit((int64_t)calm_edges_number_scale(turn, within, 12u), ANGLE_MOST);
    track->last = angle;
    track->leak = leak;
}

/* Turn of the camera out of the turning rate (step E1) */
CODE void calm_edges_turn_make(struct calm_edges_track *track, int32_t rate, int32_t angle, uint32_t leak, uint32_t since, uint32_t own, uint32_t corrects)
{
    int64_t last = calm_edges_number_limit(track->rate, SPEED_MOST), now = calm_edges_number_limit(rate, SPEED_MOST);
    int64_t twice = now * (int32_t)(since + own);     /* rate * own + (rate + last rate) / 2 * the rest */
    if (since > own)
        twice += last * (int32_t)(since - own);
    if (corrects)
        twice += (now - last) * (int32_t)own;         /* that picture got the last rate; now the middle is known */
    track->turn = calm_edges_number_scale(twice, PER_MICROSECOND, 33u);
    track->last = angle;
    track->leak = leak;
    track->rate = rate;
}

/* Wanted turn or shake (step E3), what is taken off.
 * How much of a turn belongs to the pan. The pan is a mean value and goes on for a while after its end. So a turn to the other side counts whole, and up to half the
 * speed of the pan just the turn itself is taken, so that the picture does not swing far to the other side then. Between half and the whole speed MORE is taken than
 * the turn: up to a quarter of the pan, at three quarters of its speed (there all of the pan is taken). From the whole speed on it is the pan, and a shake during
 * the pan counts in both directions. */
CODE int32_t calm_edges_pan_part(int32_t turn, int32_t pan)
{
    int32_t sign = pan < 0 ? -1 : 1, half = pan * sign / 2;
    turn *= sign;
    if (turn <= 0)
        return 0;                               /* the camera turns back already: all of it counts */
    if (turn > half)
        turn = calm_edges_number_limit(2 * (int64_t)turn - half, pan * sign);
    return turn * sign;
}

/* Rest of the zero point (step E2).
 * How much of the difference to the turn at rest counts: all of a small one, less and less from 1 degree/s on. A new state, and a turn that goes to the same side
 * for a very long time, are an error in the sum: then all of it counts. The side is that of the pan, or without one that of the slow mean of the own angle: in a
 * hand the turn itself changes its side with every shake. */
CODE static int32_t calm_edges_rest_share_find(struct calm_edges_track *track, int32_t away, uint32_t since)
{
    int32_t size = away < 0 ? -away : away, time = (int32_t)since, side = track->pan > PAN_SPEED || track->pan < -PAN_SPEED ? track->pan : track->mean;
    if (side < 0)
        track->steady = track->steady < 0 ? track->steady - time : -time;
    else
        track->steady = track->steady > 0 ? track->steady + time : time;
    if (track->age < AGE_YOUNG) {
        track->age += since;
        return away;
    }
    if (track->steady > STEADY_MOST || track->steady < -STEADY_MOST) {
        track->steady = side < 0 ? -STEADY_MOST : STEADY_MOST;
        return away;
    }
    if (size > REST_STEP) {
        size = 2 * REST_STEP - size;
        size = size > REST_LEAST ? size : REST_LEAST;
    }
    return away < 0 ? -size : size;
}

/* Wanted turn or shake (step E3), slow pans.
 * A slow pan looks like a shake that goes on. What tells them apart is the result: the picture stays bent to one side. @return as a part of a pan, 0 to 256 */
CODE static uint32_t calm_edges_bent_part(const struct calm_edges_track *track)
{
    int32_t bent = (track->mean < 0 ? -track->mean : track->mean) - BEND_FREE;
    uint32_t part = bent <= 0 ? 0u : (uint32_t)calm_edges_number_scale(bent, BEND_FACTOR, 26u);
    return part < 256u ? part : 256u;
}

/* Rest of the zero point (step E2), then wanted turn or shake (step E3).
 * Without this a pan would bend the picture up to the limit and hold it there. @param zero_most see calm_edges_own_add() @return how much of a pan it is, 0 to 256 */
CODE static uint32_t calm_edges_pan_find(struct calm_edges_track *track, uint32_t since, int32_t zero_most)
{
    int32_t speed = calm_edges_number_limit((int64_t)track->turn * (int32_t)calm_edges_divide(1000000u << 12, since) / 4096, SPEED_MOST);
    track->rest += calm_edges_number_scale(calm_edges_rest_share_find(track, speed - track->rest, since), 0x10000u - calm_edges_leak_find(MEAN_REST, since), 16u);
    track->rest = calm_edges_number_limit(track->rest, zero_most);
    speed -= track->rest;
    track->turn = calm_edges_number_scale((int64_t)speed * (int32_t)since, PER_MICROSECOND, 32u);
    track->pan += calm_edges_number_scale((int64_t)speed - track->pan, 0x10000u - calm_edges_leak_find(MEAN_PAN, since), 16u);
    int32_t size = track->pan < 0 ? -track->pan : track->pan;
    uint32_t bent = calm_edges_bent_part(track);
    uint32_t part = size <= PAN_SPEED ? 0u : (uint32_t)calm_edges_number_scale(calm_edges_number_limit((int64_t)size - PAN_SPEED, PAN_SPEED), PAN_FACTOR, 26u);
    return bent > part ? bent : part;
}

/* The turn before Canon's low cut: turn + 2 pi 0.097 Hz * sum of all turns. The mean of the sum before and after this turn counts. */
CODE void calm_edges_low_cut_remove(struct calm_edges_track *track, uint32_t since)
{
    int64_t twice = 2 * (int64_t)track->sum + track->turn;
    track->sum = calm_edges_number_limit((int64_t)track->sum + track->turn, ANGLE_MOST);
    track->turn = calm_edges_number_limit((int64_t)track->turn + calm_edges_number_scale(twice, (uint32_t)((uint64_t)LOW_CUT * since * X_FACTOR >> 26), 17u), ANGLE_MOST);
}

/* a time that grows with .since while something is so, and runs back by .back while it is not */
CODE static uint32_t calm_edges_time_follow(uint32_t time, uint32_t grows, uint32_t since, uint32_t back)
{
    return grows ? time + since : time - (time < back ? time : back);
}

/* A wrong rate that is far too large throws the word from limit to limit. Neither limit nor corner check ends that, and the times below need 6 or 30 s. So the rate itself
 * is looked at. The time runs back with a quarter of its speed: a fault with good pictures in between counts too. It ends at twice the limit, so half a second of good
 * pictures is enough after the longest fault */
CODE void calm_edges_wild_add(struct calm_edges_track *track, int32_t rate, uint32_t since)
{
    int32_t before = calm_edges_number_limit(track->rate, WILD_SWING), now = calm_edges_number_limit(rate, WILD_SWING);
    uint32_t far = calm_edges_number_limit(rate, WILD_SPEED) != rate || (before != track->rate && now != rate && (before ^ now) < 0);
    track->wild = calm_edges_time_follow(track->wild, far, since, since / 4u);
    track->wild = track->wild < 2u * CALM_EDGES_WILD_LONG ? track->wild : 2u * CALM_EDGES_WILD_LONG;
}

/* Follows how bent the picture is held, and for how long it is what no movement can do: the mean far away from 0, or the word at its limit. Quick turns to and fro do
 * both as well, each for a moment, but between two of them the picture is straight. So the time counts for one side only and begins anew when the own angle goes
 * through 0. It runs back with a quarter of its speed, so a side that is wrong again and again counts too. An input that throws the picture from side to side for ever
 * ends at .swung, which counts both sides, much later. The sum of the turns has to stay within every pan.
 * @param before own angle in the picture before */
CODE static void calm_edges_bent_add(struct calm_edges_track *track, int32_t before, uint32_t fast, uint32_t since)
{
    track->mean += calm_edges_number_scale((int64_t)track->own - track->mean, 0x10000u - calm_edges_leak_find(LEAK_MEAN, since), 16u);
    uint32_t held = calm_edges_number_limit(track->mean, BEND_MOST) != track->mean && (track->mean ^ track->own) >= 0;
    uint32_t far = held || fast >= FAST_LIMIT;
    track->bent = calm_edges_time_follow((before ^ track->own) < 0 ? 0u : track->bent, far, since, since / 4u);
    track->swung = calm_edges_time_follow(track->swung, far, since, since);
    if (calm_edges_number_limit(track->sum, SUM_MOST) != track->sum)
        track->bent = CALM_EDGES_BEND_LONG + 1u;
}

/* Rest of the zero point and wanted turn off (steps E2, E3), then the own angle (step E4).
 * A pan only takes its own turn away. It does not make the angle forget faster: that would move the edges in the rhythm of the hand all through a slow turn. */
CODE void calm_edges_own_add(struct calm_edges_track *track, uint32_t fast, uint32_t since, int32_t zero_most)
{
    uint32_t part = calm_edges_pan_find(track, since, zero_most);
    int32_t take = calm_edges_number_scale(calm_edges_number_scale((int64_t)track->pan * (int32_t)since, PER_MICROSECOND, 32u), part, 8u);
    int32_t left = track->turn - calm_edges_pan_part(track->turn, take);
    uint32_t rest = calm_edges_leak_find(LEAK_REST + fast, since);
    int32_t before = track->own;
    track->own = calm_edges_number_limit((int64_t)calm_edges_number_scale(before, rest, 16u) + left, ANGLE_MOST);
    calm_edges_bent_add(track, before, fast, since);
}
