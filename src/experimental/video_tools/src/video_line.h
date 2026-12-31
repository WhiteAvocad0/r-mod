/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_LINE_H
#define R5_VIDEO_LINE_H
#include <stdint.h>
/* Declarations, only calculation.
 * Part of --video-menu: numbers that are set digit by digit, and the line of the picture that a waveform with the type Select Line shows.
 *
 * The line is kept as a part of the height, 65536 is all of it. So it stays in the same place of the picture when the movie size changes, and the
 * unit and the menu can count it in different heights: the live picture often has fewer lines than the movie. */
#define VIDEO_LINE_MIDDLE 32768u
#define VIDEO_LINE_PARTS 65536u

uint32_t video_line_number(uint32_t part, uint32_t lines); /* the line there, 0 to lines - 1. From 2160 lines on only even ones, as the unit takes them */
uint32_t video_line_part(uint32_t line, uint32_t lines);   /* the way back: video_line_number() of it is this line again */

#define VIDEO_DIGITS 4u /* of a number; digit 0 is the thousands */
struct video_number { /* which ones can be set */
    int32_t lowest, highest;
    uint32_t step;  /* of the last digit */
    uint32_t point; /* 1: hundredths, 239 is 2.39 */
};
uint32_t video_number_digit(uint32_t number, uint32_t digit);
uint32_t video_number_text(uint32_t number, char *out); /* without zeros before it, and a zero byte at its end. Returns the letters */
#define VIDEO_NUMBER_BYTES 7u /* of the next one at the most: a sign or a point, the digits, and the zero byte */
uint32_t video_number_words(int32_t number, uint32_t point, char *out); /* the same with a minus sign, or with a point: -120, 0.05 */
/* One step up (1) or down (0) in this digit. It goes on into the digits before, and ends at the lowest and at the highest number. */
int32_t video_number_step(const struct video_number *of, int32_t number, uint32_t digit, uint32_t up);
#endif
