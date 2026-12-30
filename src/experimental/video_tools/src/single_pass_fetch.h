/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_fetch.h: gets one piece out of the borrowed memory, and notices when it has not arrived.
 *
 * What for: the copy engine says "done" when it has finished, not when the processor sees the new bytes. A buffer with its old content would look like a
 * map or like a border. So a word that cannot be in the answer, the "mark", stands in the whole buffer before each copy; where it still stands
 * afterwards, nothing has arrived. The mark has to be in the memory before the copy, not only in the cache: that does the door
 * (single_pass_door.h). Runs on the caller's task of core 0. */
#ifndef SINGLE_PASS_FETCH_H
#define SINGLE_PASS_FETCH_H
#include <stdint.h>
#include "single_pass_door.h"

#define PASS_FETCH_ROW_BYTES 640u         /* one line of the map of the brightness; every map is a multiple of it */
#define PASS_FETCH_NO_MAP 0xFFFFFFFFu     /* a word that no map can hold: a cell stops at 254 */

/** @brief Fetches one piece; when it is refused or has not arrived, twice more, a tick apart.
 *
 *  The first mark is all ones: no map holds it, for a cell stops at 254. In a picture every word is possible, so a piece that only looks missed is decided
 *  by the next copy, over another mark.
 *  @param buffer begins at a multiple of 32, holds bytes. After a no its content means nothing
 *  @param source where the piece stands in the borrowed memory, @param bytes a multiple of 32
 *  @param first place of the piece in its map, border or lines, in bytes, a multiple of 32
 *  @param new_bytes how many bytes at the begin of each PASS_FETCH_ROW_BYTES must be new. Behind them any old word may stand
 *  @return PASS_FETCH_GOOD: it is there. Else three times refused or missed: which step said no at the last try, and what it said */
struct pass_fetched single_pass_fetch_piece(uint32_t *buffer, uint64_t source, uint32_t bytes, uint32_t first, uint32_t new_bytes);
#endif
