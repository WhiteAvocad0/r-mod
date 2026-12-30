/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A letter without a picture draws nothing (scopes_lines.c). No text of the diagrams has such a letter, so the function is reached through access/.
 * Real: scopes_lines.c. The map is one of the test. Limits: a letter that is not in the list. */
#include "support/letters.h"

extern "C" void draw_one_letter(volatile uint32_t *map, char letter);

TEST(ScopesLines, ALetterWithoutAPictureDrawsNothing)
{
    DiagramMap map;
    draw_one_letter(map.words(), '?');
    EXPECT_TRUE(map == DiagramMap());
    draw_one_letter(map.words(), 'R');
    EXPECT_EQ(word_in(map, 10u, 10u, 2u, 1u), "R");
}
