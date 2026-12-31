/* SPDX-License-Identifier: GPL-2.0-or-later */
/* calm_edges: the parts of the calculation. Only for the files of this module and its tests. */
#ifndef CALM_EDGES_PART_H
#define CALM_EDGES_PART_H
#include "calm_edges.h"

#define CALM_EDGES_SINCE_MOST 500000            /* us: longer than that without an angle is a new beginning */
#define CALM_EDGES_ONE 1024                     /* the whole room at the corners, less an eighth */
#define CALM_EDGES_BEND_LONG 6000000u           /* us: held bent to one side for so long as no movement can do it, the input is wrong */
#define CALM_EDGES_SWING_LONG 30000000u         /* us: the same to both sides together. The quickest turns to and fro that were filmed gain 3 s of it in 10 s */
#define CALM_EDGES_WILD_LONG 100000u            /* us: a turning rate that no hand makes for so long is a fault: the third or fourth picture in a row, or of a few more */

/** @return a / b, rounded down; b above 0 */
uint32_t calm_edges_divide(uint32_t a, uint32_t b);
/** @return number * factor / 2^shift, rounded towards 0: with rounding down a camera at rest would slowly turn to one side */
int32_t calm_edges_number_scale(int64_t number, uint32_t factor, uint32_t shift);
/** @return number, not beyond +-most */
int32_t calm_edges_number_limit(int64_t number, int32_t most);
/** @brief e^-x, what is left of a value that leaks. @param x in 1/65536; from 8 on as 8 @return in 1/65536, at most 65535 */
uint32_t calm_edges_rest_find(uint32_t x);
/** @brief What a leak leaves. @param leak frequency in 1/1000 Hz @param since us @return in 1/65536 */
uint32_t calm_edges_leak_find(uint32_t leak, uint32_t since);
/** @brief Turn of the camera since the picture before, out of Canon's leaking angle: writes track.turn. @param since time between the two pictures */
void calm_edges_turn_find(struct calm_edges_track *track, int32_t angle, uint32_t leak, uint32_t since);
/** @brief Turn of the camera since the last picture with a good rate, out of the mean turning rate: writes track.turn. The rate covers only its own picture. Were there
 *  pictures without one before it, nobody has measured them: for these the middle between the last rate and this one counts. The angle is only kept, for what lens and
 *  sensor hold. @param rate as calm_edges_picture.rate @param since time since the last picture that had a turn @param own the part of it that the rate covers
 *  @param corrects 1: a picture before this one went on with the rate before it, because it had none. Now its turn is put right: the middle of both rates counts for it */
void calm_edges_turn_make(struct calm_edges_track *track, int32_t rate, int32_t angle, uint32_t leak, uint32_t since, uint32_t own, uint32_t corrects);
/** @brief Takes Canon's low cut out of track.turn, which was found out of Canon's angle. */
void calm_edges_low_cut_remove(struct calm_edges_track *track, uint32_t since);
/** @return the part of a turn that belongs to a pan, any unit. Between half and the whole of the pan more than the turn itself */
int32_t calm_edges_pan_part(int32_t turn, int32_t pan);
/** @brief Puts track.turn into the own angle, without the wanted turn of a pan, and counts in track.bent for how long the result cannot be true. @param fast additional leak in 1/1000 Hz
 *  @param zero_most how far the learned zero point of the turning rate may go, as .pan */
void calm_edges_own_add(struct calm_edges_track *track, uint32_t fast, uint32_t since, int32_t zero_most);
/** @brief Follows in track.wild for how long the turning rate has been one that no hand makes: too fast, or fast to one side and to the other in the next picture.
 *  Call it before track.rate becomes this rate. @param rate as calm_edges_picture.rate @param since us, of this one picture */
void calm_edges_wild_add(struct calm_edges_track *track, int32_t rate, uint32_t since);
/** @brief Near the limit a value grows more and more slowly, from 3/4 of it on, and ends at the limit without a corner. */
int32_t calm_edges_limit_soften(int32_t value, int32_t limit);
/** @return how much faster the own angle leaks near the limit, in 1/1000 Hz */
uint32_t calm_edges_limit_leak(int32_t value, int32_t limit);
/** @brief How much of the room at the corners of the picture the two words need, together with the shift and the turn that Canon has put into the matrix.
 *  An eighth of the room is kept free, for what the matrix does not show: Canon corrects lens distortion and the slant of moving things too.
 *  @return CALM_EDGES_ONE: all but that eighth is used. At most 1171 times that: no room at all */
uint32_t calm_edges_corner_load(const struct calm_edges_picture *picture, int32_t bend_x, int32_t bend_y);
#endif
