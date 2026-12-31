/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges: the symbol of Calm Edges, a member of Canon's family for Digital IS: its hand and camera, and in place of the two bars of Enhanced
 * a frame of four corners (calm_edges_choice.h).
 *
 * Nothing of Canon's picture is in R Mod. The camera reads its symbol of Enhanced from its own ROM and writes it once more into its memory with
 * other lines for the bars. A picture is a list of outlines, each with its commands and its coordinates; the head of the list says where each
 * begins. The bars are 6 of them: each twice in black (filled, and drawn with a broad line: the dark edge around it) and once in white. The upper
 * two corners stand for one bar and the lower two for the other, so the number of outlines stays, and with it all that is said about them behind
 * the list.
 *
 * Canon finds a picture by its number in one table in its ROM, and it gets the address of this table from a function whose address stands in its
 * RAM. There R Mod puts its own function. It gives our copy of the table with one picture more, at a number that Canon has deleted. While Digital IS
 * works as Calm Edges, Canon's number of Enhanced shows our symbol, so it is on the live picture as well, and the new number shows Canon's; else it is
 * the other way round. In playback Canon's number stays Canon's: it speaks of a movie that is already on the card. */
#include "calm_edges_choice.h"

#define IMAGES (CE_TABLE_WORDS - 1u) /* in Canon's table; its first word is this number */
/* A picture: its length stands before it, and in its second and fifth word */
#define HEAD_BEHIND 20u              /* where the part behind the list begins */
#define GROUP 120u                   /* where the list of outlines begins: name of the part, */
#define GROUP_LENGTH (GROUP + 2u)
#define GROUP_COUNT (GROUP + 4u)     /* then a place for each */
#define PLACES (GROUP + 6u)          /* the places count from here, in steps of two bytes */
#define BAR_BYTES 32u                /* an outline of a bar, and of two corners */
#define CORNERS_BYTES 56u
#define LONGER (6u * (CORNERS_BYTES - BAR_BYTES))
#define WHITE 22u /* and 23: the white outlines of the bars; the black ones are 0 to 3 */
#define PLAYBACK CANON_GUI_MODE_IS_PLAYBACK
/* The frame: outer edges, width of the line, length of an arm. The same line and the same height as Canon's symbols of this family */
enum { LEFT = 1000, RIGHT = 1440, TOP = 231, BOTTOM = 651, LINE = 60, ARM = 150, BLACK = 40 /* the black outlines have another origin */ };

static struct {
    volatile uint32_t ready; /* the table is complete; written last */
    uint32_t value;          /* why there is none yet: what was read */
    uint32_t canon, own;     /* what stands in the table for Enhanced and for our symbol */
} P;

/* Two bytes at an even place, and the same place written: the other two bytes of the word stay */
CODE static uint32_t half_read(uint32_t at) { return CE_READ(at & ~3u) >> (8u * (at & 2u)) & 0xFFFFu; }
CODE static void half_write(uint32_t at, uint32_t value)
{
    const uint32_t shift = 8u * (at & 2u);
    CE_WRITE(at & ~3u, (CE_READ(at & ~3u) & ~(0xFFFFu << shift)) | (value & 0xFFFFu) << shift);
}
CODE static uint32_t halves_copy(uint32_t to, uint32_t from, uint32_t bytes)
{
    for (uint32_t i = 0u; i < bytes; i += 2u)
        half_write(to + i, half_read(from + i));
    return to + bytes;
}

/* ---- the symbol ---- */
/* Which corners stand in the place of this outline: 0 none, 1 the upper two, 2 the lower two */
CODE static uint32_t corners_find(uint32_t outline)
{
    if (outline < 4u)
        return 1u + outline / 2u;
    return outline == WHITE || outline == WHITE + 1u ? 1u + outline - WHITE : 0u;
}

/* Both corners as one outline: go to the outer point, then along the edges, and close */
CODE static uint32_t corners_write(uint32_t to, uint32_t lower, uint32_t shift)
{
    static const uint16_t commands[7] DATA = {0x0602u, 0x0608u, 0x0608u, 0x0200u, 0x0806u, 0x0806u, 0x0006u}; /* twice: 2 go to, 6 and 8 a line to x and to y, 0 close */
    const int32_t y = lower ? BOTTOM : TOP, down = lower ? -1 : 1;
    half_write(to, 0xAAA0u), half_write(to + 2u, 20u), half_write(to + 4u, 14u);
    for (uint32_t i = 0u; i < 7u; ++i)
        half_write(to + 6u + 2u * i, commands[i]);
    to += 20u;
    half_write(to, 0xAAA1u), half_write(to + 2u, 36u), half_write(to + 4u, 14u);
    for (uint32_t side = 0u; side < 2u; ++side) {
        const int32_t x = side ? RIGHT : LEFT, in = side ? -1 : 1;
        const int32_t point[7] = {x, y, x + in * ARM, y + down * LINE, x + in * LINE, y + down * ARM, x};
        for (uint32_t i = 0u; i < 7u; ++i)
            half_write(to + 6u + 14u * side + 2u * i, (uint32_t)point[i] + shift);
    }
    half_write(to + 34u, 0u);
    return to + 36u;
}

/* Canon's symbol again, outline by outline, with corners for the bars. Only the lengths and the places behind the first bar are other ones then */
CODE static void symbol_make(uint32_t to, uint32_t from, uint32_t bytes)
{
    const uint32_t group = half_read(from + GROUP_LENGTH), outlines = half_read(from + GROUP_COUNT), first = 2u * half_read(from + PLACES);
    uint32_t at = to + PLACES + first;
    (void)halves_copy(to, from, PLACES + first);
    for (uint32_t i = 0u; i < outlines; ++i) {
        const uint32_t begin = 2u * half_read(from + PLACES + 2u * i), corners = corners_find(i);
        const uint32_t end = i + 1u < outlines ? 2u * half_read(from + PLACES + 2u * i + 2u) : group - 6u;
        half_write(to + PLACES + 2u * i, (at - to - PLACES) / 2u);
        at = corners ? corners_write(at, corners - 1u, i < 4u ? BLACK : 0u) : halves_copy(at, from + PLACES + begin, end - begin);
    }
    (void)halves_copy(at, from + GROUP + group, bytes - GROUP - group);
    half_write(to + GROUP_LENGTH, group + LONGER);
    CE_WRITE(to + 4u, bytes + LONGER);
    CE_WRITE(to + 16u, bytes + LONGER);
    CE_WRITE(to + HEAD_BEHIND, CE_READ(to + HEAD_BEHIND) + LONGER);
}

/* ---- the table ---- */
/* Looks at everything of Canon's that we read, then makes the symbol and the copy of the table */
CODE static struct ce_no table_make(void)
{
    const uint32_t canon = CANON_IMAGES, table = ce_own.table, symbol = ce_own.symbol;
    if (CE_READ(canon) != IMAGES)
        return (struct ce_no){CE_NO_PICTURE, CE_READ(canon)};
    const uint32_t enhanced = canon + CE_READ(canon + 4u * CE_IMAGE_ENHANCED); /* its length, then the picture */
    if (!ce_rom_ok(enhanced) || (enhanced & 3u))
        return (struct ce_no){CE_NO_PICTURE, enhanced};
    const uint32_t bytes = CE_READ(enhanced);
    if ((bytes & 3u) || bytes > 4u * CE_IMAGE_WORDS - 4u - LONGER) /* no room for ours */
        return (struct ce_no){CE_NO_PICTURE, bytes};
    const uint32_t sum = ce_sum(enhanced, 1u + bytes / 4u);
    if (sum != CE_PICTURE_SUM)
        return (struct ce_no){CE_NO_PICTURE, sum};
    CE_WRITE(symbol, bytes + LONGER);
    symbol_make(symbol + 4u, enhanced + 4u, bytes);
    CE_WRITE(table, IMAGES);
    for (uint32_t i = 1u; i <= IMAGES; ++i) /* Canon adds it to the address of the table, in 32 bits */
        CE_WRITE(table + 4u * i, canon + CE_READ(canon + 4u * i) - table);
    P.canon = enhanced - table, P.own = symbol - table;
    CE_WRITE(table + 4u * CE_IMAGE_OTHER, P.own);
    CE_WRITE(table + 4u * CE_IMAGE_PLAIN, P.canon);
    CE_WRITE(table + 4u * CE_IMAGE_OWN, P.own);
    ce_choice_api.clean(symbol, 4u * CE_IMAGE_WORDS); /* for whoever draws the picture past the cache */
    return CE_YES;
}

CODE uint32_t ce_images_entry(void)
{
    const uint32_t ours = ce_choice_now() && CE_READ(CANON_GUI_MODE) != PLAYBACK;
    CE_WRITE(ce_own.table + 4u * CE_IMAGE_ENHANCED, ours ? P.own : P.canon);
    CE_WRITE(ce_own.table + 4u * CE_IMAGE_OTHER, ours ? P.canon : P.own);
    return ce_own.table;
}

CODE struct ce_no ce_symbol_ask(void)
{
    const uint32_t function = CE_READ(CANON_IMAGES_GETTER);
    if (!P.ready)
        return (struct ce_no){CE_NO_PICTURE, P.value};
    return function == ce_own.getter ? CE_YES : (struct ce_no){CE_NO_PICTURE, function};
}

/* Every tick: makes both once, and puts our function in Canon's place again should it be gone */
CODE void ce_symbol_step(void)
{
    if (CE_READ(CANON_IMAGES_GETTER) != CANON_IMAGES_FIND)
        return; /* ours already, or Canon has not yet set it, or it is not as we know it */
    if (!P.ready) {
        const struct ce_no no = table_make();
        P.value = no.value;
        if (no.why)
            return;
        CE_BARRIER(); /* symbol and table are complete before anybody is sent there */
        P.ready = 1u;
    }
    CE_BARRIER();
    CE_WRITE(CANON_IMAGES_GETTER, ce_own.getter);
}
