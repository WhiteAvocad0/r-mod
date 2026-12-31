/* SPDX-License-Identifier: GPL-2.0-or-later */
/* video_page_form.c with a way to its static look at a row: the file itself asks only for rows that it has checked before. */
#include <video_page_form.c>

uint32_t video_page_form_property(const uint32_t *row, uint32_t number, uint32_t bytes, uint32_t words);
uint32_t video_page_form_property(const uint32_t *row, uint32_t number, uint32_t bytes, uint32_t words)
{
    return property(row, number, bytes, words);
}
