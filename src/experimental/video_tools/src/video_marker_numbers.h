/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_MARKER_NUMBERS_H
#define R5_VIDEO_MARKER_NUMBERS_H
#include <stdint.h>
#include "video_line.h"
/* Declarations, only calculation.
 * Part of --video-menu: sizes and places of the markers that the user types on the page for a number (video_number_page.h). What is chosen from a list stands
 * in video_settings.h, and these numbers live as the values there do: the menu writes, the file keeps, the worker puts them to work.
 *
 * In the file a number takes 16 bits, counted from its lowest one, + 1. 0 says "never chosen", and the start value counts. The place in the file is the
 * number of the list below, so new ones come at the end. An image without markers keeps what the file has, so that it is there again in one that has them. */
#define VIDEO_USERS 3u /* user markers */
enum video_marker_number {
    VIDEO_MARKER_WIDE, /* the ratio of one's own of the aspect marker, hundredths */
    VIDEO_MARKER_HIGH,
    VIDEO_MARKER_USER, /* from here on: of user marker 1, then the same of 2 and 3 */
    VIDEO_MARKER_WIDTH = VIDEO_MARKER_USER, /* points of a picture that is 1080 high */
    VIDEO_MARKER_HEIGHT,
    VIDEO_MARKER_MAGNIFICATION, /* percent of the area that it is a part of */
    VIDEO_MARKER_USER_WIDE,     /* a ratio of its own */
    VIDEO_MARKER_USER_HIGH,
    VIDEO_MARKER_X, /* of its middle, from the middle of the picture; upwards */
    VIDEO_MARKER_Y,
    VIDEO_MARKER_LEFT, /* of its corner, from that of the picture; downwards */
    VIDEO_MARKER_TOP,
    VIDEO_MARKER_USER_2,
    VIDEO_MARKER_OF_USER = VIDEO_MARKER_USER_2 - VIDEO_MARKER_USER,
    VIDEO_MARKER_NUMBERS = VIDEO_MARKER_USER + 3 * VIDEO_MARKER_OF_USER
};
#define VIDEO_MARKER_WORDS ((VIDEO_MARKER_NUMBERS + 1u) / 2u) /* of the file */
#define VIDEO_MARKER_ROOM (2u * VIDEO_MARKER_WORDS)

struct video_marker_state {
    volatile uint16_t stored[VIDEO_MARKER_ROOM]; /* worker: from the file */
#if defined(R5_MARKERS) && R5_MARKERS
    volatile uint16_t menu[VIDEO_MARKER_ROOM];   /* Canon's GUI task: chosen since the start; 0: not touched */
    volatile uint16_t used[VIDEO_MARKER_ROOM];   /* worker: at work now; 0: not yet */
#endif
};
extern struct video_marker_state video_marker_state;

#if defined(R5_MARKERS) && R5_MARKERS
struct video_number video_marker_range(uint32_t number); /* which values it can have */
int32_t video_marker_chosen(uint32_t number);            /* what the menu shows */
int32_t video_marker_used(uint32_t number);              /* what counts for the lines, the start value until it is known */
void video_marker_choose(uint32_t number, int32_t value); /* Canon's GUI task. A value out of the range changes nothing */
#endif

/* Worker, called by video_settings.c */
void video_marker_use(void);
void video_marker_to_file(volatile uint32_t *words); /* VIDEO_MARKER_WORDS */
void video_marker_from_file(const uint32_t *words);
#endif
