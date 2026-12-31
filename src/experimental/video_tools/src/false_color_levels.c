/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * Opt-in --false-color (false_color.h): which brightness gets which colour, for each kind of picture. Numbers in, numbers
 * out: this file reads nothing of the camera's.
 *
 * The picture has 10 bits (codes 0 to 1023) and the unit compares 12 bits, so a code is four steps. From dark to bright:
 * purple (black is lost), blue (just above it), green (18 % gray), pink (one stop more), yellow (just below the end) and
 * red (white is lost). Between them the picture stays as it is. */
#include "false_color.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

/* A code of the picture in the 12 bits of the unit: its first and its last step */
#define FIRST(code) (4u * (code))
#define LAST(code) (4u * (code) + 3u)
#define BRIGHTEST 4095u

/* A brightest code is believed from 613 on: every pink range ends below it, the highest one at 608 */
#define CLIP_LEAST 613u
#define CLIP_MOST 1023u

enum { STANDARD, CANON_LOG, CANON_LOG_3, HDR_PQ, CURVES };

struct curve {
    uint16_t clip;                    /* usual brightest code, for a picture that does not say its own */
    struct false_range green, pink;   /* 12 bits, as the two next ones */
    uint16_t purple_to, blue_to;
    uint16_t yellow_below, red_below; /* yellow and red begin so many codes below the brightest one */
};
static const struct curve curves[CURVES] DATA = {
    /* The camera's own tone curve is not published. These numbers are a choice, and were not compared with a gray card */
    [STANDARD] = {1023u, {FIRST(391u), LAST(426u)}, {FIRST(572u), LAST(608u)}, LAST(27u), LAST(31u), 54u, 20u},
    /* V = 0.45310179 log10(10.1596 x + 1) + 0.12512248, with x = 1 at 90 % reflection. Green lies around x = 0.2 and pink
     * around x = 0.4, a tenth of a stop to each side. The ends are those of Canon Log 3 at its brightest */
    [CANON_LOG] = {1020u, {FIRST(342u), LAST(361u)}, {FIRST(443u), LAST(466u)}, LAST(133u), LAST(141u), 46u, 17u},
    /* Green and pink as before, 7.5 % of the light to each side. The ends stand in log3_ends */
    [CANON_LOG_3] = {1020u, {1367u, 1441u}, {1727u, 1811u}, 0u, 0u, 0u, 0u},
    /* SMPTE ST 2084, full range. Black below about 0.0015 nit, blue below 0.014, green 23 to 28, pink 55 to 67 nit; yellow
     * from about 68 % and red from about 84 % of the brightest light */
    [HDR_PQ] = {732u, {FIRST(379u), LAST(396u)}, {FIRST(460u), LAST(478u)}, LAST(7u), LAST(25u), 43u, 20u},
};

/* The ends of Canon Log 3. The light X at which the picture clips depends on the ISO speed, in ten steps of a third of a stop:
 *   X = 16 * 2^((k - 9) / 3) for k = 0 to 9; the brightest code is 685 at k = 0 and about 37 more for each step.
 * Purple goes to 0.00015 X and blue to 0.0004 X; yellow begins at 0.75 X and red at 0.90 X. Their level is 4 * 1023 * V with
 *   V = 0.36726845 log10(14.98325 x + 1) + 0.12240537 above x = 0.014, V = 1.9754798 x + 0.12512219 below.
 * The camera's code has no logarithm, so the results stand here; a test calculates each of them. */
#define LOG3_STEPS 10u
#define LOG3_FIRST_CLIP 685u
#define LOG3_CLIP_STEP 37u
struct ends {
    uint16_t purple_to, blue_to, yellow_from, red_from;
};
static const struct ends log3_ends[LOG3_STEPS] DATA = {
    {514u, 518u, 2561u, 2675u}, {515u, 520u, 2706u, 2821u}, {516u, 522u, 2852u, 2968u}, {517u, 525u, 2999u, 3116u},
    {518u, 528u, 3147u, 3264u}, {520u, 533u, 3295u, 3413u}, {522u, 538u, 3444u, 3562u}, {524u, 545u, 3594u, 3712u},
    {527u, 553u, 3743u, 3862u}, {531u, 564u, 3893u, 4012u},
};

/* The curve that the picture was made with. A number that is not known counts as the camera's own tone curve */
CODE static uint32_t curve_of(uint32_t gamma)
{
    if (gamma == 2u)
        return CANON_LOG;
    if (gamma == 3u)
        return HDR_PQ;
    return gamma == 5u ? CANON_LOG_3 : STANDARD;
}

/* The row whose brightest code is nearest */
CODE static const struct ends *log3_row(uint32_t clip)
{
    uint32_t k = 0u;
    /* the first code that is nearer to row k + 1 than to row k */
    uint32_t next = LOG3_FIRST_CLIP + LOG3_CLIP_STEP - LOG3_CLIP_STEP / 2u;
    for (; k < LOG3_STEPS - 1u && clip >= next; ++k)
        next += LOG3_CLIP_STEP;
    return &log3_ends[k];
}

CODE static void set(struct false_range *range, uint32_t from, uint32_t to)
{
    range->from = (uint16_t)from;
    range->to = (uint16_t)to;
}

CODE void false_color_levels(uint32_t gamma, uint32_t clip, struct false_range range[FALSE_RANGES])
{
    uint32_t number = curve_of(gamma);
    const struct curve *curve = &curves[number];
    /* The camera's own tone curve always ends at the highest code, so there Canon's word is not asked */
    uint32_t top = number != STANDARD && clip >= CLIP_LEAST && clip <= CLIP_MOST ? clip : curve->clip;
    /* The dark ends are fixed for a curve, the bright ones are counted down from the brightest code */
    uint32_t purple_to = curve->purple_to, blue_to = curve->blue_to;
    uint32_t yellow_from = FIRST(top - curve->yellow_below), red_from = FIRST(top - curve->red_below);
    if (number == CANON_LOG_3) {
        const struct ends *ends = log3_row(top);
        purple_to = ends->purple_to;
        blue_to = ends->blue_to;
        yellow_from = ends->yellow_from;
        red_from = ends->red_from;
    }
    /* Purple and blue touch each other, as yellow and red do: no level has two colours, and none between two is left out */
    set(&range[FALSE_PURPLE], 0u, purple_to);
    set(&range[FALSE_BLUE], purple_to + 1u, blue_to);
    set(&range[FALSE_GREEN], curve->green.from, curve->green.to);
    set(&range[FALSE_PINK], curve->pink.from, curve->pink.to);
    set(&range[FALSE_YELLOW], yellow_from, red_from - 1u);
    set(&range[FALSE_RED], red_from, BRIGHTEST);
}

#ifdef R5_VIDEO_MENU
CODE void false_color_levels_chosen(uint32_t choice, uint32_t gamma, uint32_t clip, struct false_range range[FALSE_RANGES])
{
    static const uint8_t gammas[] DATA = {[FALSE_COLOR_STANDARD] = 0u, [FALSE_COLOR_LOG_3] = 5u, [FALSE_COLOR_PQ] = 3u}; /* Canon's numbers */
    const uint32_t by_hand = choice != FALSE_COLOR_AUTO && choice < sizeof gammas, wanted = by_hand ? gammas[choice] : gamma;
    false_color_levels(wanted, wanted == gamma ? clip : 0xFFFFu, range);
}
#endif
