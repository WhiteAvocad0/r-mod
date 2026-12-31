/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Canon's functions and memory, through single_pass_door.h. single_pass_area.c: the borrowed memory of one count, see single_pass_area.h.
 *
 * From the start of the memory on: a border, the copies of the picture, a border, the map, a border. The borders hold a pattern: when a unit writes where it
 * must not, one of them is no longer whole, and the map is not used. The processor touches this memory only through the copy engine (single_pass_door.h).
 */
#include "single_pass_canon.h"
#include "single_pass_words.h"
#include "single_pass_area.h"
#include "single_pass_fetch.h"

#define AREA_WINDOW 3u                    /* upper half of its address: reader and writer may use this window only */
#define PICTURE_WINDOW 1u                 /* the same of Canon's picture: the only one that the copy engine may read there */
#define AREA_STEP 32u                     /* target and length of a copy: multiples of it */
#define PICTURE_STEP 16u                  /* source of a copy: Canon's live picture stands at multiples of 16, also at odd ones. Of 8 was never seen */
#define PICTURE_TRIES 2u                  /* own choice. From one picture to the next it is 8.3 ms or more, a copy takes 0.25 ms: two changes in a row do not fit */
#define BORDERS 3u
#define BORDER_WORDS (PASS_BORDER_BYTES / 4u)
#define ROW_WORDS (PASS_FETCH_ROW_BYTES / 4u)
#define MAP_COPIES 7u                     /* from one row to the whole map, each twice as long as the one before */
#define PATTERN_FIRST 0x5AC3A53Cu         /* own choice: no word that a picture or a map is likely to hold */
#define PATTERN_STEP 0x01000193u          /* own choice: odd, so every word of a border is another one */

_Static_assert(PASS_FETCH_ROW_BYTES << MAP_COPIES == PASS_MAP_BYTES && PASS_FETCH_ROW_BYTES <= PASS_BORDER_BYTES, "rows of a map");

/* Where a border begins, counted from the start of the memory */
static uint32_t single_pass_area_border_find(const struct pass_area *area, uint32_t border)
{
    const uint32_t places[BORDERS] = {0u, PASS_BORDER_BYTES + area->picture_bytes, 2u * PASS_BORDER_BYTES + area->picture_bytes + PASS_MAP_BYTES};
    return places[border];
}

/* Where the map begins, counted the same way */
static uint32_t single_pass_area_map_find(const struct pass_area *area)
{
    return single_pass_area_border_find(area, 1u) + PASS_BORDER_BYTES;
}

/* What stands in this word of this border */
static uint32_t single_pass_area_pattern_calculate(uint32_t border, uint32_t word)
{
    return PATTERN_FIRST + (border * BORDER_WORDS + word) * PATTERN_STEP;
}

int single_pass_area_ask(struct pass_area *area)
{
    area->question++;
    return single_pass_door_area_ask(area->question);
}

int single_pass_area_grant_receive(struct pass_area *area)
{
    /* Takes every answer that has come. Ours is the one to the newest question; any other memory goes back at once, or Canon would miss it for ever */
    struct pass_grant grant;
    int taken = 0;
    while (single_pass_door_area_grant_receive(&grant)) {
        /* The same answer once more: this memory goes back, or has gone back, with the first one. And what is ours now is never given back here, also not
         * when an answer to an older question names it */
        if (grant.handle == area->handle && (area->grant.bytes || grant.question == area->answered))
            continue;
        if (area->grant.bytes || grant.question != area->question) {
            single_pass_door_area_return(&grant);
            continue;
        }
        area->grant = grant;
        area->answered = grant.question;
        area->handle = grant.handle;
        taken = 1;
    }
    return taken;
}

/* Before anything else goes into the memory. @return the copy that was refused, else the last one */
static struct pass_fetched single_pass_area_borders_paint(const struct pass_area *area, uint32_t *buffer)
{
    struct pass_fetched painted = {PASS_FETCH_GOOD, 0};
    for (uint32_t border = 0; border < BORDERS && painted.step == PASS_FETCH_GOOD; border++) {
        for (uint32_t word = 0; word < BORDER_WORDS; word++)
            buffer[word] = single_pass_area_pattern_calculate(border, word);
        painted = single_pass_door_memory_write(area->grant.address + single_pass_area_border_find(area, border), buffer,
                                                         PASS_BORDER_BYTES);
    }
    return painted;
}

struct pass_fetched single_pass_area_map_clear(const struct pass_area *area, uint32_t *buffer)
{
    uint64_t map = area->grant.address + single_pass_area_map_find(area);
    for (uint32_t word = 0; word < ROW_WORDS; word++)
        buffer[word] = PASS_FETCH_NO_MAP;
    struct pass_fetched cleared = single_pass_door_memory_write(map, buffer, PASS_FETCH_ROW_BYTES);
    /* One row from the processor, then the engine copies what is there already behind itself: 640 bytes, 1280, and so on up to the whole map */
    for (uint32_t bytes = PASS_FETCH_ROW_BYTES; bytes < PASS_MAP_BYTES && cleared.step == PASS_FETCH_GOOD; bytes *= 2u)
        cleared = single_pass_door_memory_copy(map + bytes, map, bytes);
    return cleared;
}

/* Field by field: an image has no memset() for a whole structure */
static void single_pass_area_unread_note(struct pass_spoiled *spoiled, enum pass_part part, uint32_t place, struct pass_fetched fetched)
{
    spoiled->how = PASS_SPOIL_UNREAD;
    spoiled->part = part;
    spoiled->place = place;
    spoiled->wanted = 0u;
    spoiled->found = 0u;
    spoiled->step = fetched.step;
    spoiled->answer = fetched.answer;
}

/* The first word of this border that is not as it was painted. @return 0: there is none */
static int single_pass_area_wrong_word_find(uint32_t border, const uint32_t *buffer, struct pass_spoiled *spoiled)
{
    for (uint32_t word = 0; word < BORDER_WORDS; word++) {
        uint32_t wanted = single_pass_area_pattern_calculate(border, word);
        if (buffer[word] != wanted) {
            *spoiled = (struct pass_spoiled){PASS_SPOIL_PAINTED, (enum pass_part)border, word * 4u, wanted, buffer[word], PASS_FETCH_GOOD, 0};
            return 1;
        }
    }
    return 0;
}

int single_pass_area_borders_compare(const struct pass_area *area, uint32_t *buffer, struct pass_spoiled *spoiled)
{
    /* A border that cannot be read is noted, and the next ones are looked at all the same: one that is painted over is the worse news, and it wins */
    int whole = 1;
    for (uint32_t border = 0; border < BORDERS; border++) {
        uint64_t source = area->grant.address + single_pass_area_border_find(area, border);
        struct pass_fetched fetched = single_pass_fetch_piece(buffer, source, PASS_BORDER_BYTES, 0u, PASS_FETCH_ROW_BYTES);
        if (fetched.step != PASS_FETCH_GOOD) {
            if (whole)
                single_pass_area_unread_note(spoiled, (enum pass_part)border, 0u, fetched);
            whole = 0;
        } else if (single_pass_area_wrong_word_find(border, buffer, spoiled)) {
            return 0;
        }
    }
    return whole;
}

/* The units count addresses in 32 bits: behind the end of a window they would begin at its start again */
static int single_pass_area_is_in_one_window(uint32_t low, uint32_t bytes)
{
    return bytes - 1u <= 0xFFFFFFFFu - low;
}

/* Canon's picture, only whole when the same one is still the newest after its copy. @param first where it goes. @return PASS_REFUSED_NOT: it is there */
static enum pass_refused single_pass_area_live_picture_copy(uint64_t first, uint32_t lines, struct pass_picture_copy *picture)
{
    struct pass_picture found;
    int whole = single_pass_door_picture_find(&found);
    uint64_t address = found.address;
    picture->tries++;
    picture->lines_after = 0u;            /* of the try before */
    picture->frame_after = 0u;
    picture->address_low = (uint32_t)address;
    picture->address_high = (uint32_t)(address >> 32);
    picture->lines_before = found.lines;
    picture->frame_before = found.frame;
    /* Only what the engine may copy: a whole picture of the wanted size, in its window, at a multiple of 16 */
    if (!whole)
        return PASS_REFUSED_NO_PICTURE;
    if (found.lines != lines)
        return PASS_REFUSED_LINES;
    if (picture->address_high != PICTURE_WINDOW || picture->address_low % PICTURE_STEP ||
        !single_pass_area_is_in_one_window(picture->address_low, lines * PASS_PICTURE_LINE_BYTES))
        return PASS_REFUSED_ADDRESS;
    picture->copy = single_pass_door_memory_copy(first, address, lines * PASS_PICTURE_LINE_BYTES);
    if (picture->copy.step != PASS_FETCH_GOOD)
        return PASS_REFUSED_COPY;
    /* Is it still the newest one? If not, Canon may have written into it during the copy */
    whole = single_pass_door_picture_find(&found);
    picture->lines_after = found.lines;
    picture->frame_after = found.frame;
    return whole && found.address == address && found.frame == picture->frame_before ? PASS_REFUSED_NOT : PASS_REFUSED_MOVED;
}

/* Canon's picture. When it was replaced during the copy the new one is taken at once, for nothing can be a better moment: it is new, so it stays the
 * newest for almost a whole picture. A try after the caller's pause can meet the same moment of a picture again and again, when that pause is close to a
 * whole number of pictures */
static enum pass_refused single_pass_area_newest_picture_copy(uint64_t first, uint32_t lines, struct pass_picture_copy *picture)
{
    enum pass_refused why = PASS_REFUSED_MOVED;
    for (uint32_t tries = 0; tries < PICTURE_TRIES && why == PASS_REFUSED_MOVED; tries++)
        why = single_pass_area_live_picture_copy(first, lines, picture);
    return why;
}

/* The first copy is Canon's picture. The others are made from the first, so that all show the same moment */
static enum pass_refused single_pass_area_picture_copy(const struct pass_area *area, const struct pass_order *order,
                                                                struct pass_picture_copy *picture)
{
    uint64_t first = area->grant.address + PASS_BORDER_BYTES;
    uint32_t bytes = order->lines * PASS_PICTURE_LINE_BYTES;
    enum pass_refused why = single_pass_area_newest_picture_copy(first, order->lines, picture);
    for (uint32_t copy = 1; copy < order->copies && why == PASS_REFUSED_NOT; copy++) {
        picture->copy = single_pass_door_memory_copy(first + (uint64_t)copy * bytes, first, bytes);
        if (picture->copy.step != PASS_FETCH_GOOD)
            why = PASS_REFUSED_COPY;
    }
    return why;
}

enum pass_refused single_pass_area_fill(struct pass_area *area, const struct pass_order *order, uint32_t *buffer, struct pass_words *words,
                                                 struct pass_picture_copy *picture)
{
    uint32_t low = (uint32_t)area->grant.address, bytes = (uint32_t)order->copies * order->lines * PASS_PICTURE_LINE_BYTES;
    area->picture_bytes = bytes;
    /* Is the memory where the units can reach it, at a place that a copy may have, and large enough for all five parts? */
    const uint32_t needed = BORDERS * PASS_BORDER_BYTES + bytes + PASS_MAP_BYTES;
    if (area->grant.address >> 32 != AREA_WINDOW || low % AREA_STEP || area->grant.bytes < needed || !single_pass_area_is_in_one_window(low, needed))
        return PASS_REFUSED_AREA;
    if (!single_pass_plan_fill(order, low + PASS_BORDER_BYTES, low + single_pass_area_map_find(area), words))
        return PASS_REFUSED_AREA;         /* the order alone was found good before, so it is these places that do not fit */
    area->map_new_bytes = single_pass_plan_map_new_bytes_find(order->kind);
    /* Borders, then ones in the place of the map, then the picture: it comes last, so that it is as new as possible when the count begins */
    picture->copy = single_pass_area_borders_paint(area, buffer);
    if (picture->copy.step == PASS_FETCH_GOOD)
        picture->copy = single_pass_area_map_clear(area, buffer);
    return picture->copy.step == PASS_FETCH_GOOD ? single_pass_area_picture_copy(area, order, picture) : PASS_REFUSED_PAINT;
}

int single_pass_area_is_map_written(const struct pass_area *area, uint32_t *row)
{
    /* Row by row, only the bytes that the unit writes for this kind of diagram. A word of ones that still stands there was not written yet */
    uint64_t map = area->grant.address + single_pass_area_map_find(area);
    for (uint32_t first = 0; first < PASS_MAP_BYTES; first += PASS_FETCH_ROW_BYTES) {
        if (single_pass_fetch_piece(row, map + first, PASS_FETCH_ROW_BYTES, 0u, area->map_new_bytes).step != PASS_FETCH_GOOD)
            return 0;
        for (uint32_t word = 0; word < area->map_new_bytes / 4u; word++)
            if (row[word] == PASS_FETCH_NO_MAP)
                return 0;
    }
    return 1;
}

int single_pass_area_has_only_ones(const struct pass_area *area, uint32_t *row)
{
    uint64_t map = area->grant.address + single_pass_area_map_find(area);
    for (uint32_t first = 0; first < PASS_MAP_BYTES; first += PASS_FETCH_ROW_BYTES) {
        single_pass_words_clear(row, PASS_FETCH_ROW_BYTES);          /* a copy that does not arrive must not look like ones */
        if (single_pass_door_memory_read(row, map + first, PASS_FETCH_ROW_BYTES).step != PASS_FETCH_GOOD)
            return 0;
        for (uint32_t word = 0; word < ROW_WORDS; word++)
            if (row[word] != PASS_FETCH_NO_MAP)
                return 0;
    }
    return 1;
}

/* Something in the memory that goes to the caller in pieces */
struct pass_extent {
    uint64_t source;
    uint32_t bytes, new_bytes;            /* new_bytes: as in single_pass_fetch.h */
    enum pass_part part;
};

/* Piece after piece, in order and without a gap. A piece that does not come ends it */
static int single_pass_area_extent_read(const struct pass_extent *extent, const struct pass_taker *taker, struct pass_spoiled *spoiled)
{
    for (uint32_t first = 0; first < extent->bytes; first += taker->bytes) {
        uint32_t piece = extent->bytes - first < taker->bytes ? extent->bytes - first : taker->bytes;
        struct pass_fetched fetched = single_pass_fetch_piece(taker->buffer, extent->source + first, piece, first, extent->new_bytes);
        if (fetched.step != PASS_FETCH_GOOD) {
            single_pass_area_unread_note(spoiled, extent->part, first, fetched);
            return 0;
        }
        taker->take(taker->context, taker->buffer, first, piece);
    }
    return 1;
}

int single_pass_area_map_read(const struct pass_area *area, const struct pass_taker *taker, struct pass_spoiled *spoiled)
{
    const struct pass_extent map = {area->grant.address + single_pass_area_map_find(area), PASS_MAP_BYTES, area->map_new_bytes, PASS_PART_MAP};
    return single_pass_area_extent_read(&map, taker, spoiled);
}

int single_pass_area_lines_read(const struct pass_area *area, const struct pass_lines *lines, const struct pass_taker *taker,
                                         struct pass_spoiled *spoiled)
{
    const struct pass_extent wanted = {area->grant.address + PASS_BORDER_BYTES + (uint64_t)lines->first * PASS_PICTURE_LINE_BYTES,
                                       (uint32_t)lines->number * PASS_PICTURE_LINE_BYTES, PASS_FETCH_ROW_BYTES, PASS_PART_LINES};
    return single_pass_area_extent_read(&wanted, taker, spoiled);
}

void single_pass_area_return(struct pass_area *area)
{
    single_pass_door_area_return(&area->grant);
    single_pass_words_clear(&area->grant, sizeof area->grant);
}
