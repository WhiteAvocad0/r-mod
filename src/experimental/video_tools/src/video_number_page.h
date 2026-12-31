/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_NUMBER_PAGE_H
#define R5_VIDEO_NUMBER_PAGE_H
#include <stdint.h>
#include "video_number_canon.h"
/* Declarations, no hardware.
 * Part of --video-menu: the page on which a number is set digit by digit, for the row "Select Line" and for sizes and places of the markers.
 *
 * It shows which numbers can be chosen, four digits, and the buttons OK and Cancel. Up, down and the dials change the digit in the frame, left and right
 * move the frame, SET goes on to the next digit and presses a button. A finger can do all of it too. Only OK keeps the number.
 *
 *   video_number_form.c   the description of the page, made once in the camera from two pages of Canon's
 *   video_number_page.c   opening it, and what Canon calls while it is open; on Canon's GUI task
 *   video_line.c          the calculation */

/* ---- the items of the page ---- */
enum {
    NUMBER_OK = 2, NUMBER_CANCEL,
    NUMBER_FIELD, /* what a finger touches, for each of the first three digits; nobody sees it */
    NUMBER_FRAME = 7,
    NUMBER_DIGIT = 10,
    NUMBER_DOWN_FIELD = 13, NUMBER_DOWN_PATCH, NUMBER_DOWN_ARROW,
    NUMBER_UP_FIELD, NUMBER_UP_PATCH, NUMBER_UP_ARROW,
    NUMBER_FIELD_4, NUMBER_FRAME_4, NUMBER_DIGIT_4, /* the fourth digit, which Canon's page does not have */
    NUMBER_RANGE, /* the line with the lowest and the highest number */
    NUMBER_SIGN,  /* a minus sign before the digits, or a point between the second and the third. Only in an image with markers, the others need none */
};
#define NUMBER_LEFT 224u /* of the first digit */
#define NUMBER_STEP 74u  /* from digit to digit */

#define NUMBER_SIGN_X 200u /* of the sign, and of a point */
#define NUMBER_POINT_X 348u
#define NUMBER_SIGN_Y 220u
#define NUMBER_SIGN_WIDTH 24u

#if defined(R5_MARKERS) && R5_MARKERS
#define NUMBER_FORM_BYTES 1420u
#else
#define NUMBER_FORM_BYTES 1388u
#endif
/* Writes the description of the page. Returns its words, or 0: Canon's pages are not as we know them, or there is no room. Then there is none. */
uint32_t video_number_form(uint32_t *out, uint32_t room);

/* ---- the page ---- */
struct video_number_state { /* Canon's GUI task. What Canon reads or writes for as long as the page is open */
    uint32_t frames[6][4]; /* the frame of an item, 0, the item, and Canon's note whether it is large now */
    uint32_t touch[3][6];  /* for digits, arrows and buttons. The last word: Canon's function that says what a finger means, 0: none */
    int32_t number, before; /* the number on the page, and the one with which it was opened */
    uint32_t focus;         /* 0 to 3 a digit, then OK, Cancel */
    uint32_t of;            /* which one it is: enum video_marker_number, or VIDEO_NUMBER_OF_LINE */
    uint32_t lines;         /* of the movie when the page was opened. Its size can change meanwhile, and the number is a line of this one */
};
extern struct video_number_state video_number_state;

uint32_t video_movie_lines(void); /* of a movie in the size that is chosen now */
#define VIDEO_NUMBER_OF_LINE 0xFFu
void video_number_open(uint32_t number, const char *title); /* above the page with its row. When Canon does not make it, that page stays */
#endif
