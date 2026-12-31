/* SPDX-License-Identifier: GPL-2.0-or-later */
/* calm_edges: how much a movie picture has to be bent (perspective) so that its edges stay calm while the camera shakes. Lens and sensor hold the middle of the
 * picture; with a wide lens the edges still move, because a turn of the camera changes the perspective. Canon's Digital IS corrects that with the angle of the
 * stabilizer, and that angle leaks away when the stabilizer has used much of its travel. This module takes the leak out again and adds up the turn of the camera
 * by itself. It gives two numbers for each picture, nothing else: no order to lens or sensor. Pure arithmetic in whole numbers, no Canon.
 *
 * Units: angle 1/65536 rad; inside also 1/256 of it. Count: Canon's step of the perspective, 64 * angle / (227 * focal length in mm). Word: 1/256 count, as in
 * Canon's matrix. Points: of 8K, 0 is the middle of the picture. Times: microseconds.
 * Signs: angles as Canon's controller gives them; the words as Canon's (up/down has the other sign than its angle).
 * Everything runs in one task; the state belongs to the caller. */
#ifndef CALM_EDGES_H
#define CALM_EDGES_H
#include <stdint.h>

enum calm_edges_axis { CALM_EDGES_YAW, CALM_EDGES_PITCH, CALM_EDGES_AXES };     /* left/right, up/down; also x and y of a point */
enum calm_edges_lens { CALM_EDGES_LENS_OTHER, CALM_EDGES_LENS_RF35_F18, CALM_EDGES_LENSES };
enum calm_edges_result {
    CALM_EDGES_RESULT_CANON,                    /* leave Canon's words in the matrix; .word holds the same ones */
    CALM_EDGES_RESULT_OWN                       /* write .word */
};
enum calm_edges_rate {                          /* where the turn of the camera since the picture before comes from */
    CALM_EDGES_RATE_UNUSED,                     /* out of Canon's angle: as long as nobody has shown that the rate is good on this camera */
    CALM_EDGES_RATE_MISSING,                    /* it should come out of the rate, but there is none for this picture: a single one goes on with the last rate, from the
                                                 * second one in a row on Canon's words */
    CALM_EDGES_RATE_GOOD                        /* out of .rate */
};
enum calm_edges_matrix {                        /* places in the 12 words that Canon hands to SetHom */
    CALM_EDGES_MATRIX_ON,                       /* 0: the picture stays as it is */
    CALM_EDGES_MATRIX_CENTER_X, CALM_EDGES_MATRIX_CENTER_Y,                     /* points */
    CALM_EDGES_MATRIX_X_BY_X, CALM_EDGES_MATRIX_X_BY_Y, CALM_EDGES_MATRIX_X_SHIFT,            /* turn of the picture, 2^25 = 1; shift, 1/256 point */
    CALM_EDGES_MATRIX_Y_BY_X, CALM_EDGES_MATRIX_Y_BY_Y, CALM_EDGES_MATRIX_Y_SHIFT,
    CALM_EDGES_MATRIX_BEND_X, CALM_EDGES_MATRIX_BEND_Y,                         /* the two words of this module */
    CALM_EDGES_MATRIX_ONE, CALM_EDGES_MATRIX_WORDS
};

enum calm_edges_scale {
    CALM_EDGES_SCALE_OWN, CALM_EDGES_SCALE_HELD,                                /* .factor * strength */
    CALM_EDGES_SCALE_LIMIT, CALM_EDGES_SCALES = CALM_EDGES_SCALE_LIMIT + CALM_EDGES_AXES                       /* words */
};

#define CALM_EDGES_LIMIT_MOST 255               /* counts */
#define CALM_EDGES_KEPT 4u                      /* angles kept: so many pictures may be under way at the same time. A power of 2 */

struct calm_edges_strength {                    /* correction = own * own angle + held * angle that lens and sensor hold, both in 1/256 */
    int16_t own, held;
};
struct calm_edges_angle {                       /* what Canon's controller says for one picture */
    uint32_t frame;                             /* number of the picture */
    uint32_t known;                             /* 0: nothing was read, or it was not good */
    int32_t angle[CALM_EDGES_AXES];             /* before the share between lens and body */
    uint32_t leak[CALM_EDGES_AXES];             /* what the angle loses 4000 times a second, in 1/65536 of itself (belongs to the step of the leak) */
};
struct calm_edges_picture {
    uint32_t frame;                             /* number of the picture; numbers may be missing or come twice */
    uint32_t period;                            /* time from one picture to the next */
    uint32_t active;                            /* 0: the user chose something else: back to Canon's words, softly */
    uint32_t focal;                             /* mm */
    int32_t limit[CALM_EDGES_AXES];             /* counts, how far the picture may be bent; calm_edges_limit_find() */
    uint32_t output[CALM_EDGES_AXES];           /* half width and half height of the part of the sensor picture that is shown */
    uint32_t source[CALM_EDGES_AXES];           /* the same of the whole picture that is there: no corner may leave it */
    uint32_t share[CALM_EDGES_AXES];            /* part of the angle that the body holds, 0 to 255 */
    int32_t position[CALM_EDGES_AXES];          /* position of the stabilizer in the lens, as an angle; 0 without one */
    struct calm_edges_strength strength;        /* calm_edges_strength_find(); own = 0: Canon's words */
    uint32_t rated;                             /* enum calm_edges_rate */
    int32_t rate[CALM_EDGES_AXES];              /* mean turning rate of the camera over the time of this one picture, its zero point taken off; signs as the angles.
                                                 * 1/256 of 1/65536 rad/s: 292817 is 1 degree/s */
    uint32_t aside;                             /* 1: this calculation goes on, but Canon's words stand in the picture, or those of another one: .word is Canon's, or a soft
                                                 * way to them. So it knows the movement already when its words are wanted again */
    const int32_t *matrix;                      /* Canon's CALM_EDGES_MATRIX_WORDS words for this picture, not changed */
};
struct calm_edges_words { int32_t word[CALM_EDGES_AXES]; };

struct calm_edges_track {                       /* state of one axis */
    int32_t last;                               /* Canon's angle in the last picture that had one */
    uint32_t leak;                              /* and its leak */
    int32_t turn;                               /* since that picture, 1/256 */
    int32_t sum;                                /* of all turns, 1/256 */
    int32_t rest;                               /* turn that Canon's gyro shows at rest, as .pan */
    int32_t steady;                             /* us, for how long the camera has turned to the same side; its sign is the side */
    uint32_t age;                               /* us since the state is new, counts for the first seconds */
    int32_t pan;                                /* wanted turn, 1/256 of 1/65536 rad/s */
    int32_t own;                                /* own angle, 1/256 */
    int32_t mean;                               /* its slow mean: how bent the picture is held */
    uint32_t bent;                              /* us, for how long the result has been one that no movement of a camera makes, on one side; */
    uint32_t swung;                             /* and on both sides together */
    int32_t rate;                               /* the last one that was used */
    uint32_t wild;                              /* us, for how long the rate has been one that no hand makes; runs back while it is right */
    uint32_t same;                              /* us, for how long Canon's angle, or the rate, has not changed */
    int32_t want;                               /* word that belongs to it */
    int32_t gap;                                /* word: what is still missing to the new source after a change of the source; fades */
    int32_t out, canon;                         /* the last words: given out, Canon's */
};
struct calm_edges {
    struct calm_edges_angle angle[CALM_EDGES_KEPT];
    struct calm_edges_track track[CALM_EDGES_AXES];
    uint32_t started, frame;                    /* 1: .frame is the last picture */
    uint32_t since;                             /* time since the last picture with an angle */
    uint32_t primed;                            /* 1: track.last is valid */
    uint32_t wait;                              /* us with Canon's words still to go, because the input was wrong */
    uint32_t doubt;                             /* us, the last such time; doubles when it was wrong again, fades while all is right */
    uint32_t repeated;                          /* how often the same number has come in a row */
    uint32_t rated;                             /* 1: the turns come out of the rate, 0: out of Canon's angle */
    uint32_t single;                            /* a single picture without a rate went on with the last one: 1 the last picture did, 2 the one before the last one, and that is put right */
    uint32_t runs;                              /* 1: the last picture had a turn, its words were worked out */
    uint32_t base;                              /* 1: own words are followed, 0: Canon's */
    uint32_t load;                              /* how much of the room at the corners is used, 1024 = all */
    uint32_t focal, factor;                     /* focal length and the factor from angle to word that belongs to it */
    uint32_t scaled;                            /* 0: .scale is not valid */
    int32_t scale[CALM_EDGES_SCALES];           /* follow focal length, strength and limit softly: the ring of a zoom moves in steps of 1 mm */
};

/** @brief Forgets everything, also the word that is on the screen. Before the first picture, and at once when lens, movie mode, crop or setting change: what was
 *  worked out belongs to another picture then, and the next word is Canon's. For a switch that the user turns off set .active = 0 instead and go on calling: the
 *  word then goes back to Canon's within about a second, without a jump. */
void calm_edges_state_clear(struct calm_edges *state);
/** @brief The strength for a lens. Only the RF 35mm F1.8 is measured: 0.7 and 0, the calmest one in fast and slow turns. For every other lens it is
 *  calculated on the PC, from the movements of 21 recordings, fast turns and walking counting most, for lenses that bend straight lines more or less than an ideal
 *  one: 0.8 from 14 to 28 mm, less from there on (0.5 at 50 mm), and Canon's words below 14 and above 50 mm.
 *  A fisheye, a tilted lens and one that is not known at all must not get here: they are the caller's to find, with .active = 0.
 *  @param focal mm, as Canon counts with it now; a zoom may change it with every picture @return {0, 0}: leave this lens to Canon */
struct calm_edges_strength calm_edges_strength_find(uint32_t lens, uint32_t focal);
/** @return counts for .limit: 4.8 degree, never less than the 44 of the 35 mm. A wide lens needs more counts for the same turn, but gets at most 85, the most that Canon
 *  itself uses: 4.5 degree at 17 mm, 3.7 at 14 mm. The caller may go less far: ce_limit_find() does so with every lens that was not measured */
int32_t calm_edges_limit_find(uint32_t focal);
/** @return the strength that counted for the own angle in the last picture, in 1/256: with a zoom it follows calm_edges_strength_find() softly. 0: no own word was worked out */
uint32_t calm_edges_strength_now_read(const struct calm_edges *state);
/** @brief Keeps the angle of one picture until its words are asked for. Call it when Canon reads the angle. */
void calm_edges_angle_keep(struct calm_edges *state, const struct calm_edges_angle *angle);
/** @brief The words for one picture. Call it for each picture, in their order. An input that is missing, that stands still or that no camera can make leads to Canon's
 *  words, without a jump, and the own ones come back by themselves: after 5 s, after at most 30 s when it was wrong again and again. A wrong input that looks like a
 *  movement cannot be seen here (wrong sign, a wrong table of leaks); the picture is then not calm, but it is not held bent either. The caller has to check these once.
 *  @param words the two words, always valid @return enum calm_edges_result */
uint32_t calm_edges_picture_calculate(struct calm_edges *state, const struct calm_edges_picture *picture, struct calm_edges_words *words);
#endif
