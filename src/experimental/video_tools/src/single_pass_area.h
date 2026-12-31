/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_area.h: the memory of one count. It is borrowed from Canon, holds the copies of the live picture and the map, and goes back afterwards.
 *
 *   border | picture, 1, 2 or 4 times | border | map | border
 *
 * A border is a known pattern. If it has changed after the count, a part has written outside of its place, and the map is worth nothing. The place of the
 * map is full of ones before the count, which no map can hold: where they still stand the writer has not been, where none is left it has finished. Everything here
 * runs on the caller's task of core 0. */
#ifndef SINGLE_PASS_AREA_H
#define SINGLE_PASS_AREA_H
#include <stdint.h>
#include "single_pass_machine.h"
#include "single_pass_plan.h"
#include "single_pass_door.h"

#define PASS_BORDER_BYTES 640u            /* own choice: one line of the map. The lent buffer has to hold at least so much */

struct pass_area {
    struct pass_grant grant;              /* bytes 0: we have none */
    uint32_t question;                    /* number of the last question */
    uint32_t answered, handle;            /* number of the last question that had its answer, and the handle in it */
    uint32_t picture_bytes;               /* all copies together */
    uint32_t map_new_bytes;               /* of each PASS_FETCH_ROW_BYTES of the map: so many does the unit write, the rest keeps what was there before */
};

/* What came back after the count is worth nothing: why, and where */
enum pass_spoil {
    PASS_SPOIL_NOT,
    PASS_SPOIL_UNREAD,                    /* a copy was refused or has not arrived, three times. Harmless, it passes: nobody knows whether the map is right */
    PASS_SPOIL_PAINTED                    /* a border has changed: a unit has written where it must not */
};
enum pass_part { PASS_PART_BORDER_FIRST, PASS_PART_BORDER_MIDDLE, PASS_PART_BORDER_LAST, PASS_PART_MAP, PASS_PART_LINES };
struct pass_spoiled {
    enum pass_spoil how;
    enum pass_part part;
    uint32_t place;                       /* bytes from the begin of the part: the first wrong word, or the piece that did not come */
    uint32_t wanted, found;               /* of the first wrong word; 0 when nothing could be read */
    enum pass_fetch_step step;            /* PASS_SPOIL_UNREAD: which step said no, at the last of the three tries */
    int32_t answer;                       /* and what it said: the answer of Canon's service, or as enum pass_fetch_step says */
};

/* Which picture of Canon's was looked at, last, and what the copying into the memory said. For a log: with the reason of the refusal it shows which condition
 * the camera did not meet. Address, lines and frame are 0 when nobody looked for a picture of Canon's: a made one, or a no before it */
struct pass_picture_copy {
    uint32_t address_low, address_high;   /* where it stands. Upper half: the window */
    uint32_t lines_before, lines_after;   /* before and after its copy. After: 0 when the copy was not made */
    uint32_t frame_before, frame_after;   /* the same for the number of its frame */
    struct pass_fetched copy;             /* of the last copy into the memory, or of the one that was refused: a border, the picture, or it once more */
    uint32_t tries;                       /* how often a picture of Canon's was looked for. 2: Canon went on to its next one during the first copy */
};

/** @brief Asks Canon for the memory. @return 0: Canon has not taken the question */
int single_pass_area_ask(struct pass_area *area);
/** @brief Looks whether the answer is there. A second grant, or one for an older question, goes back at once.
 *  @return 1: the memory is ours since this call */
int single_pass_area_grant_receive(struct pass_area *area);

/** @brief Puts borders, the ones in the place of the map and the picture into the memory and makes the plan for these places. When Canon goes on to its next picture during the copy, that next
 *  one is copied at once: it has only just begun to be the newest, so there is time for a whole copy until it is replaced. That is tried once, without a
 *  wait. @param buffer lent, at least PASS_BORDER_BYTES
 *  @param picture what was found, for the log; fields that this call does not come to stay as they are. @return PASS_REFUSED_NOT: all is there. Else the
 *  first reason: PASS_REFUSED_AREA, _PAINT, _NO_PICTURE, _LINES, _ADDRESS, _COPY or _MOVED */
enum pass_refused single_pass_area_fill(struct pass_area *area, const struct pass_order *order, uint32_t *buffer, struct pass_words *words,
                                                 struct pass_picture_copy *picture);

/** @brief Are all borders as they were painted? One that cannot be read does not end the look: a painted one behind it is the worse news.
 *  @param spoiled is written only with a no. @return 1: all three were read and are whole */
int single_pass_area_borders_compare(const struct pass_area *area, uint32_t *buffer, struct pass_spoiled *spoiled);

/** @brief Has the writer put down its whole map? It looks at every word that this kind of diagram writes, so the order of writing does not matter. A word
 *  that still holds the ones is looked at again some ticks later. For a stop whose writer has told no end: the map itself is not used.
 *  @pre the copy engine may work: single_pass_look_may_copy(). @param row a buffer of our own of PASS_FETCH_ROW_BYTES, at a multiple of 32
 *  @return 1: nothing is left to write. 0: something is, or it could not be read, or the camera began to switch off */
int single_pass_area_is_map_written(const struct pass_area *area, uint32_t *row);

/** @brief Fills the whole place of the map with ones: before a count, and for the proof that nobody writes there any more. One row comes out of the buffer,
 *  then each copy makes it twice as much: 8 copies instead of 128. @pre no unit works there, the copy engine may work
 *  @param buffer at least PASS_FETCH_ROW_BYTES, at a multiple of 32. @return the copy that was refused, else the last one */
struct pass_fetched single_pass_area_map_clear(const struct pass_area *area, uint32_t *buffer);
/** @brief The other half of the proof: do all bytes in the place of the map still hold the ones? One try alone, for a no costs only another round.
 *  @pre the place was filled some ticks ago, the copy engine may work. @param row as for single_pass_area_is_map_written()
 *  @return 1: yes. 0: a word has changed, or it could not be read, or the camera began to switch off */
int single_pass_area_has_only_ones(const struct pass_area *area, uint32_t *row);

/* Gets the map, or lines of the picture, piece by piece. first: the place of the piece in the map or in these lines, in bytes */
typedef void pass_take_fn(void *context, const void *piece, uint32_t first, uint32_t bytes);
/* Who gets the pieces, and through which buffer: a multiple of 32 bytes, at least PASS_BORDER_BYTES */
struct pass_taker {
    uint32_t *buffer;
    uint32_t bytes;
    pass_take_fn *take;
    void *context;
};
/** @brief Copies the map out. @param spoiled is written only with a no. @return 0: a piece could not be read, those behind it were not handed over */
int single_pass_area_map_read(const struct pass_area *area, const struct pass_taker *taker, struct pass_spoiled *spoiled);
/** @brief Copies whole lines out of the first copy of the picture, the same picture that was counted. @pre the lines are in the picture.
 *  @return as for the map */
int single_pass_area_lines_read(const struct pass_area *area, const struct pass_lines *lines, const struct pass_taker *taker,
                                         struct pass_spoiled *spoiled);

/** @brief Gives the memory back. @pre no part of the hardware uses it any more */
void single_pass_area_return(struct pass_area *area);
#endif
