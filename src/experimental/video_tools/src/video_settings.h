/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_SETTINGS_H
#define R5_VIDEO_SETTINGS_H
#include <stdint.h>
#include "video_marker_numbers.h"
#include "video_menu.h"
/* Declarations, no hardware.
 * Part of --video-menu: what the user has chosen on R Mod's page in Canon's menu, one value for each setting.
 *
 * A value is a place in the list of the row, 0 for the first line (video_rows.c). The menu, on Canon's GUI task, writes what is chosen;
 * the worker reads the file and puts the values to work at its next tick. The tools show nothing while the menu is on the screen, so a
 * change is seen when it closes. The buttons of the quick row choose too, on the worker, and only while no page is open.
 * Who writes says so first and then looks at the other side: "moving" below, for the values of the file and for the buttons, and the page that is about
 * to open (video_page_busy()). If both say it at the same moment, the page wins. So two tasks never write a word at the same time, and no lock is needed.
 *
 * The file: a byte for each setting, its number + 1. 0 says "never chosen", and the start value counts. The place in the file is the number
 * below, so a number is never used for something else. New settings come at the end; an older file has 0 there. The first 20 bytes stand in one piece, the
 * others behind the words that came after those (VIDEO_WORD_ROWS). The number is the place in the list too, but for the types of the waveform and
 * the displays of the framing lines: their lists can change, their numbers in the file never do (video_settings.c). A byte that this image does not know is
 * kept, so that it is there again in an image that does. */
enum video_setting {
    VIDEO_SET_SCOPE_REAR,      /* the diagram on the rear screen: on, off */
    VIDEO_SET_SCOPE_FINDER,    /* and in the viewfinder */
    VIDEO_SET_SCOPE_KIND,      /* waveform, vectorscope, and in an image that has them the diagrams of counted.h */
    VIDEO_SET_SCOPE_OPACITY,   /* how much of the picture the whole diagram hides (scopes_look.c) */
    VIDEO_SET_WAVEFORM_SIZE,   /* normal, twice as large, as large as the picture allows */
    VIDEO_SET_WAVEFORM_SIDE,   /* right, left */
    VIDEO_SET_WAVEFORM_TYPE,   /* one trace; the same with a spot; the trace of one line of the picture; red, green, blue side by side; Y, Pb, Pr side by side */
    VIDEO_SET_WAVEFORM_GAIN,   /* all levels, half of them, a quarter of them fill the height */
    VIDEO_SET_WAVEFORM_LEVEL,  /* from which level on, only with a gain */
    VIDEO_SET_WAVEFORM_SCALE,  /* the lines and numbers in it: on, off */
    VIDEO_SET_VECTOR_SIDE,     /* right, left */
    VIDEO_SET_VECTOR_GAIN,     /* the whole diagram, its middle twice, four times as large */
    VIDEO_SET_VECTOR_SCALE,    /* the circle, boxes and letters in it: on, off */
    VIDEO_SET_COLOUR_KEY,      /* the key to the colours of false color: on, off */
    VIDEO_SET_MARKERS,         /* on which displays the framing lines are: a bit for each */
    VIDEO_SET_CANON_HISTOGRAM, /* Canon's own histogram: away while a diagram is there, always there (canon_histogram.h) */
    VIDEO_SET_TRACE_ATTACK,    /* how bright few points of the picture are in the diagram: as counted, brighter, brightest (scopes_trace.h) */
    VIDEO_SET_TRACE_PERSISTENCE, /* what was there before goes at once, soon, slowly */
    VIDEO_SET_VECTOR_TYPE,     /* the whole picture; the same with a spot */
    VIDEO_SET_VECTOR_SIZE,     /* as VIDEO_SET_WAVEFORM_SIZE; the two larger ones not with VIDEO_GAIN_FOUR */
    VIDEO_SET_WAVEFORM_HDR_SCALE, /* what the lines of an HDR PQ picture stand for: percent of the signal, brightness in nits */
    VIDEO_SET_WAVEFORM_LINES,  /* more lines in the waveform: none, the levels of Canon's zebra */
    VIDEO_SET_FALSE_COLOR,     /* on which displays the colours are: a bit for each, as R5_FALSE_COLOR, whose value counts at the start */
    VIDEO_SET_COLOUR_LEVELS,   /* for which kind of picture their levels are: that on the display, or one that is always meant (false_color.h) */
    /* The markers, with the values of markers.h. Their numbers stand in video_marker_numbers.h */
    VIDEO_SET_MARKER_CENTER,   /* a colour, or off, as in all of them */
    VIDEO_SET_MARKER_CENTER_TYPE,
    VIDEO_SET_MARKER_HORIZONTAL,
    VIDEO_SET_MARKER_VERTICAL,
    VIDEO_SET_MARKER_GRID,
    VIDEO_SET_MARKER_ASPECT,   /* or a mask */
    VIDEO_SET_MARKER_RATIO,
    VIDEO_SET_MARKER_SAFE,     /* or a mask */
    VIDEO_SET_MARKER_SAFE_BASIS, /* what the safe area is a part of: the whole picture, the part inside the aspect marker */
    VIDEO_SET_MARKER_SAFE_PERCENT,
    VIDEO_SET_USER_COLOUR,     /* from here on: user marker 1, then the same five of 2 and of 3 */
    VIDEO_SET_USER_SIZE,
    VIDEO_SET_USER_AREA,
    VIDEO_SET_USER_RATIO,
    VIDEO_SET_USER_PLACE,
    VIDEO_SET_USER_2,
    VIDEO_SET_OF_USER = VIDEO_SET_USER_2 - VIDEO_SET_USER_COLOUR,
    /* Buttons and touch, with --quick-row. None of these makes a diagram begin anew */
    VIDEO_SET_SCOPE_TAP = VIDEO_SET_USER_COLOUR + 3 * VIDEO_SET_OF_USER, /* what a tap on the diagram on the rear screen does: nothing, twice as large
                                * and back, also Fullscreen (quick_tap.c) */
    VIDEO_SET_QUICK_BUTTON,    /* which button opens the quick row when it is held: depth of field, SET, Magnify (quick_hold.c) */
    VIDEO_SET_QUICK_HINT,      /* the hint in the viewfinder which button that is: on until it has been used there, off (quick_hint.c) */
    VIDEO_SET_MENU_COLOUR,     /* the colours of our pages in the menu: orange as in a Cinema EOS, or those of one of Canon's tabs (video_page.c). No diagram begins anew */
    VIDEO_SETTINGS
};
#define VIDEO_ON 0u /* in each list with "On" and "Off" */
#define VIDEO_OFF 1u
#define VIDEO_KIND_VECTOR 1u
/* The diagrams of counted.h. The list of the row has no gap for one that is not in the image, but in the file each has the same number in all images */
#ifdef R5_HISTOGRAM
#define VIDEO_KIND_HISTOGRAM 2u
#define VIDEO_KIND_CIE 3u
#else
#define VIDEO_KIND_CIE 2u
#endif
#define VIDEO_KIND_CIE_IN_FILE 3u
#if defined(R5_HISTOGRAM) || defined(R5_CIE)
#define VIDEO_COUNTED_KINDS 1 /* the list has one of them */
#endif
#ifdef R5_CIE
#define CIE_CHOSEN (video_setting_chosen(VIDEO_SET_SCOPE_KIND) == VIDEO_KIND_CIE)
#else
#define CIE_CHOSEN 0u
#endif
#ifdef R5_CIE
#define VIDEO_KINDS (VIDEO_KIND_CIE + 1u)
#else
#define VIDEO_KINDS VIDEO_KIND_CIE
#endif
/* The diagrams with the window of the vectorscope, and with its settings for size and place */
#ifdef R5_CIE
#define VIDEO_KIND_LIKE_VECTOR(kind) ((kind) == VIDEO_KIND_VECTOR || (kind) == VIDEO_KIND_CIE)
#else
#define VIDEO_KIND_LIKE_VECTOR(kind) ((kind) == VIDEO_KIND_VECTOR)
#endif
#define VIDEO_HISTOGRAM_HIDE 0u
#define VIDEO_MENU_COLOURS 7u /* as many groups as Canon has */
#define VIDEO_SHOW_BOTH 3u /* of VIDEO_SET_MARKERS: rear screen 1, viewfinder 2 */
enum { VIDEO_TYPE_LINE, VIDEO_TYPE_SPOT, VIDEO_TYPE_ONE_LINE, VIDEO_TYPE_RGB, VIDEO_TYPE_YPBPR };
#define VIDEO_VECTOR_SPOT 1u
#define VIDEO_GAIN_NONE 0u
#define VIDEO_GAIN_FOUR 2u
#define VIDEO_NORMAL 0u     /* of VIDEO_SET_WAVEFORM_SIZE and VIDEO_SET_VECTOR_SIZE */
#define VIDEO_FULLSCREEN 2u /* such a diagram has one place */
#define VIDEO_LEVELS_TWICE 5u  /* 0 to 50 %: with a higher first level and half of the levels Canon's function stops the camera */
#define VIDEO_SCALE_NITS 1u /* of VIDEO_SET_WAVEFORM_HDR_SCALE */
#define VIDEO_LINES_ZEBRA 1u /* of VIDEO_SET_WAVEFORM_LINES */
#define VIDEO_SETTINGS_ROOM 64u  /* bytes, a multiple of 4 */
#define VIDEO_SETTINGS_FIRST 20u /* so many of them stand in the first piece of the file, for ever */
enum { VIDEO_TAP_OFF, VIDEO_TAP_TWICE, VIDEO_TAP_FULLSCREEN };
enum { VIDEO_BUTTON_DOF, VIDEO_BUTTON_SET, VIDEO_BUTTON_MAGNIFY };

/* Two files with the same content, written one after the other: when the power goes while one is written, the other one is whole. An image without the
 * pages knows the first file only. So this one always has the values of now, and when it comes back without settings, such an image has written it since:
 * then its choice goes over the settings of the second file. Until both have them again, the second one is written last. */
#define VIDEO_FILES 2u
#define VIDEO_FILE_PATH_2 "B:/RMODTOO2.CFG"

struct video_settings_state {
    volatile uint8_t menu[VIDEO_SETTINGS_ROOM];   /* Canon's GUI task: chosen since the start, value + 1; 0: not touched */
    volatile uint32_t count;                      /* Canon's GUI task: how often something was chosen; written after the value */
    volatile uint8_t stored[VIDEO_SETTINGS_ROOM]; /* worker: from the file */
    volatile uint8_t used[VIDEO_SETTINGS_ROOM];   /* worker: at work now, value + 1; 0: not yet */
    uint32_t turn;                                /* worker: the number in the files, higher by 1 with each change that is written */
    volatile uint32_t moving;                     /* worker: 1 while it writes "stored", or a button of the quick row a value. No page opens then (video_page.c) */
    uint32_t changes;                             /* worker: how often "used" has changed. Another number, and a diagram begins anew */
    volatile uint32_t line;                       /* Canon's GUI task: which line of the picture Select Line shows; VIDEO_LINE_CHOSEN */
    uint32_t line_stored, line_used;              /* worker: the word of the file; the line at work now, as a part of the height */
    volatile uint32_t read;                       /* worker: how often "stored" was written anew; written after the values */
#ifdef R5_QUICK_ROW
    volatile uint32_t place[2];                   /* where the user has moved a diagram: waveform and parade, vectorscope; VIDEO_PLACE_... */
#endif
};
extern struct video_settings_state video_settings_state;

/* The line for the type Select Line, as a part of the height (video_line.h). In the file it is a word of its own, 0 in an older one: the middle */
#define VIDEO_LINE_CHOSEN 0x10000u
uint32_t video_line(void);               /* what the menu shows */
void video_line_choose(uint32_t part);   /* Canon's GUI task */

#ifdef R5_QUICK_ROW
/* A diagram that a finger has moved on the rear screen (quick_drag.c): its middle, x / 4 and y / 4 in points of the 1024 x 682 of this screen, in two
 * bytes. 0: it stands at the right or left, as Position says. In the file it is one more word behind the settings, with 0 in an older file.
 * Written by the menu on Canon's GUI task, or by the worker while no page is open, as the settings themselves. */
#define VIDEO_PLACE(x, y) ((x) / 4u | (y) / 4u << 8)
#define VIDEO_PLACE_X(place) (((place) & 0xFFu) * 4u)
#define VIDEO_PLACE_Y(place) (((place) >> 8 & 0xFFu) * 4u)
#define VIDEO_PLACE_BITS 0xFFFFu
#define VIDEO_PLACE_SINCE_START 0x10000u /* chosen since the start, so the file does not count any more */
uint32_t video_place(uint32_t vector);                    /* 0: not moved */
void video_place_choose(uint32_t vector, uint32_t place); /* 0: back to where Position says */
#endif

uint32_t video_setting_most(uint32_t setting);   /* how many values it can have */
uint32_t video_setting_values(uint32_t setting); /* how many can be chosen now */
uint32_t video_setting_chosen(uint32_t setting); /* what the menu shows */
uint32_t video_setting_is(uint32_t setting, uint32_t value); /* 1: this value counts for the tools. 0 for each value until it is known */
uint32_t video_setting_used(uint32_t setting);   /* the value that counts for the tools, the start value until it is known */
void video_setting_choose(uint32_t setting, uint32_t value); /* Canon's GUI task */
#ifdef R5_QUICK_ROW
void video_marks_switch(uint32_t display); /* worker, a button of the quick row: the framing lines on this display only, 0 rear screen, 1 viewfinder */
#endif

/* Worker, called by video_settings_file.c */
void video_settings_use(void); /* the chosen values count from now on, and video_choice_state.choice is made from them */
#define VIDEO_WORD_PLACES (1u + VIDEO_SETTINGS_FIRST / 4u) /* how many settings, their first bytes; then the places of both diagrams, 0 without --quick-row */
#define VIDEO_WORD_LINE (VIDEO_WORD_PLACES + 1u)
#define VIDEO_WORD_ROWS (VIDEO_WORD_LINE + 1u) /* the bytes of the settings from VIDEO_SETTINGS_FIRST on */
#define VIDEO_WORD_NUMBERS (VIDEO_WORD_ROWS + (VIDEO_SETTINGS_ROOM - VIDEO_SETTINGS_FIRST) / 4u) /* video_marker_to_file() */
#define VIDEO_SETTINGS_WORDS (VIDEO_WORD_NUMBERS + VIDEO_MARKER_WORDS)
void video_settings_to_file(volatile uint32_t *words); /* VIDEO_SETTINGS_WORDS */
void video_settings_from_file(const uint32_t *words); /* the same words */
void video_settings_from_choice(uint32_t choice, uint32_t before); /* over them: the choice of an image without the menu, and the one it had found, or 0 */
#endif
