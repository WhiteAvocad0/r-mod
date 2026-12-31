/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges: Calm Edges as the fourth choice of the dial functions, the screen behind the M-Fn button: one dial goes through up to five settings
 * that the user has picked, the other one through the values of the marked setting. For movies Digital IS can be one of the five
 * (calm_edges_choice.h).
 *
 * When this screen opens, Canon notes a row for each of the settings: where its values stand, how many there are, and which one is set. For that, and
 * for each step of the dial, it asks the same three functions as the overview page, and there we add ours (calm_edges_overview.c). Here is what
 * belongs to this screen alone: whether it is this screen that asks, and the picture for each value.
 *
 * Canon looks up the new value in the list of the row after each step. So the steps go through our four only when that row has them. When something
 * was missing as the screen opened, it keeps Canon's three. Ours come when Canon asks for the list of this row anew, normally at the next opening. */
#include "calm_edges_choice.h"

/* CANON_DIAL_ROWS: what Canon notes for a setting. It empties all rows before it opens the screen, and leaves them when it closes */
#define ROWS 5u
#define ROW(i) (CANON_DIAL_ROWS + 28u * (i)) /* number of the setting */
#define LIST 4u                              /* where its values stand */
#define COUNT 12u
#define VIEW 20u                             /* what draws the row; the last that is noted */
#define THIS_SETTING 9u                      /* Canon's number of Digital IS among the dial functions */
#define CHOICES 4u
#define PICTURE 0x40000000u                  /* a picture, by its number */

CODE uint32_t ce_dials_ask(uint32_t list)
{
    const uint32_t there = CE_READ(CANON_DIAL_SCREEN);
    for (uint32_t i = 0u; i < ROWS; ++i) {
        const uint32_t row = ROW(i);
        if (CE_READ(row) != THIS_SETTING || (!there && CE_READ(row + VIEW))) /* another setting, or left from the last time */
            continue;
        if (list == row + LIST || (CE_READ(row + LIST) == ce_own.values && CE_READ(row + COUNT) == CHOICES))
            return CE_DIALS_OURS;
    }
    return there ? CE_DIALS_CANONS : CE_DIALS_NONE;
}

/* The picture of a value of Digital IS on this screen, and that it is one picture. The whole of Canon's function, with ours beside its three. Canon
 * does not ask for the pictures again after a step of the dial. So each of the two has a number that always shows the same symbol, also beside Canon's
 * three: Canon's own number of Enhanced shows ours while Calm Edges is on. Without our table of pictures it shows Canon's */
CODE uint32_t ce_dials_picture_entry(uint32_t value, uint32_t answer)
{
    uint32_t picture = 0u;
    if (value == CE_OWN)
        picture = PICTURE | CE_IMAGE_OWN;
    else if (value == CE_CANONS_ENHANCED)
        picture = PICTURE | (ce_symbol_ask().why ? CE_IMAGE_ENHANCED : CE_IMAGE_PLAIN);
    else if (value < CE_CANONS_ENHANCED)
        picture = PICTURE | (value ? CE_IMAGE_ON : CE_IMAGE_OFF);
    CE_WRITE(answer, picture);
    CE_WRITE(answer + 8u, 1u);
    return 1u;
}
