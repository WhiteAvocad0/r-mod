/* SPDX-License-Identifier: GPL-2.0-or-later */
/* For the test of a letter that nobody has drawn a picture for: all callers in scopes_lines.c name known ones. */
#include <scopes_lines.c>

void draw_one_letter(volatile uint32_t *map, char letter);
void draw_one_letter(volatile uint32_t *map, char letter)
{
    struct pen pen = {.map = map, .line_words = 160u, .columns = 512u, .lines = 128u, .cell = CELL_COUNT, .at = {NOWHERE, NOWHERE}};
    draw_letter(&pen, 10, 10, 1, letter);
    put_back(&pen, 0u);
    put_back(&pen, 1u);
}
